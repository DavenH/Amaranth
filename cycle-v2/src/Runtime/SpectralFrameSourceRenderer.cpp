#include "Runtime/SpectralFrameSourceRenderer.h"

#include "Graph/GraphCompiler.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Nodes/Trimesh/Dsp/TrimeshPhaseAccumulator.h"
#include "Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.h"
#include "Runtime/PreparedCycleEnvelopeBank.h"
#include "Runtime/PreparedOscillatorRegion.h"
#include "Runtime/PreparedTrimeshMorphBinding.h"
#include "Runtime/TrimeshMorphResolver.h"

#include <Array/ScopedAlloc.h>
#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Curve/Curve.h>
#include <Curve/Rasterization/Rasterizer/VoiceRasterizer.h>
#include <Util/LogRegionMapping.h>

#include <array>
#include <cstring>
#include <vector>

namespace CycleV2 {

void SpectralFrameSourceRenderer::prepareVariants(int buffer, int laneCount, int capacity) {
    scratchBuffer = buffer;
    storage.resize((size_t) laneCount * capacity);
    variants.resize((size_t) laneCount);
    for (int lane = 0; lane < laneCount; ++lane) {
        variants[(size_t) lane].samples = { storage.data() + lane * capacity, capacity };
    }
}

template<typename Render>
void SpectralFrameSourceRenderer::renderPositions(
        const PreparedCycleEnvelopeBank& envelopes,
        const MorphPosition& morph,
        int count,
        Render render) {
    for (int i = 0; i < (int) variants.size(); ++i) {
        auto& variant = variants[(size_t) i];
        variant.position = jlimit(0.f, 1.f, envelopes.value(scratchBuffer, i));
        variant.owner = i;
        for (int j = 0; j < i; ++j) {
            if (variant.position == variants[(size_t) j].position) {
                variant.owner = j;
                break;
            }
        }
        if (variant.owner == i) {
            render(morph.withTime(variant.position), variant.samples.withSize(count));
        }
    }
}

void SpectralFrameSourceRenderer::retainDistinctOutputs(int count) {
    // Integrated phase can stay different after two scratch positions meet.
    for (int i = 0; i < (int) variants.size(); ++i) {
        auto& variant = variants[(size_t) i];
        variant.owner = i;
        for (int j = 0; j < i; ++j) {
            if (std::memcmp(variant.samples.get(), variants[(size_t) j].samples.get(),
                    (size_t) count * sizeof(float)) == 0) {
                variant.owner = j;
                break;
            }
        }
    }
}

void SpectralFrameSourceRenderer::copyVariant(int lane, Buffer<float> left, Buffer<float> right) {
    auto samples = variants[(size_t) variantFor(lane)].samples.withSize(left.size());
    samples.copyTo(left);
    samples.copyTo(right);
}

namespace {

class PreparedSourceCore final {
public:
    bool prepare(
            const GraphExecutionPlan& plan,
            const GraphExecutionStep& step) {
        configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
                step.configuration.value);
        if (configuration == nullptr
                || configuration->mesh == nullptr
                || step.outputs.empty()) {
            return false;
        }
        outputDomain = step.outputs.front().domain;
        morphBinding.bind(plan, step);
        reset();
        return true;
    }

    void reset() {
        morphResolver.reset(
                configuration != nullptr ? configuration->morph : MorphPosition(),
                true);
    }

    int varyingScratchBuffer(const PreparedCycleEnvelopeBank* envelopes) const {
        const int buffer = morphBinding.scratchBufferIndex();
        return configuration->enabled && envelopes != nullptr && envelopes->hasLaneVariation(buffer)
                && TrimeshMorphResolver::usesScratch(
                        MorphDimensions::trimesh(configuration->dimensionCount),
                        outputDomain, configuration->primaryViewAxis, configuration->scratchSourceEnabled)
                ? buffer : -1;
    }

    MorphPosition resolveMorph(const SpectralFrameSourceRenderRequest& request) {
        CycleDsp::ScopedSourceRenderStage morphStage(
                request.performance,
                CycleDsp::SourceRenderStage::MorphResolution);
        const TrimeshMorphInputs inputs = request.context != nullptr
                ? morphBinding.inputsFor(
                        *request.context,
                        request.blockSampleOffset,
                        request.voiceSamplePosition,
                        request.cycleEnvelopes, 0)
                : TrimeshMorphInputs {};
        return morphResolver.resolve(
                inputs,
                configuration->morph,
                outputDomain,
                configuration->primaryViewAxis,
                request.blockSampleOffset,
                request.elapsedSamples,
                request.context != nullptr ? request.context->timing.sampleRate : 44100.0,
                configuration->scratchSourceEnabled,
                configuration->dimensionCount);
    }

    void captureRaster(
            const SpectralFrameSourceRenderRequest& request,
            const MorphPosition& morph,
            Buffer<float> values) const {
        if (outputDomain != PortDomain::TimeSignal
                && outputDomain != PortDomain::SpectralMagnitudeSignal
                && outputDomain != PortDomain::SpectralPhaseSignal) {
            return;
        }
        const auto stage = outputDomain == PortDomain::TimeSignal
                ? CycleDsp::SpectralStage::TimeRaster
                : outputDomain == PortDomain::SpectralMagnitudeSignal
                        ? CycleDsp::SpectralStage::MagnitudeRaster
                        : CycleDsp::SpectralStage::PhaseRaster;
        std::array<float, 3> morphValues {
                morph.time.getCurrentValue(),
                morph.red.getCurrentValue(),
                morph.blue.getCurrentValue()
        };
        const Buffer<float> capturedValues = outputDomain == PortDomain::TimeSignal
                ? values
                : values.section(1, request.activeHarmonicCount);
        for (int channel = 0; channel < 2; ++channel) {
            request.capture->capture(
                    stage,
                    channel,
                    capturedValues,
                    { morphValues.data(), (int) morphValues.size() });
        }
    }

    PortDomain outputDomain { PortDomain::TimeSignal };
    std::shared_ptr<const TrimeshConfiguration> configuration;

private:
    PreparedTrimeshMorphBinding morphBinding;
    TrimeshMorphResolver morphResolver;
};

class TimeFrameSourceRenderer final : public SpectralFrameSourceRenderer {
public:
    bool prepare(
            const GraphExecutionPlan& plan,
            const GraphExecutionStep& step,
            int maximumFrameSize,
            const PreparedCycleEnvelopeBank* envelopes,
            int laneCount) {
        if (!core.prepare(plan, step)) {
            return false;
        }
        rasterizer.setDimensionality(
                core.configuration->dimensionCount, core.configuration->staticSlice.get(), MorphDimensions::Plane::YellowRed);
        rasterizer.setCalcDepthDimensions(false);
        rasterizer.setPrepareIntegrals(false);
        rasterizer.setGuideCurveProvider(core.configuration->guideCurveProvider.get());
        rasterizer.setCubeResolver(
                core.configuration->deltaOverlay.get(),
                core.configuration->deltaOverlay != nullptr
                        ? &TrimeshMeshDeltaOverlay::resolveFromContext
                        : nullptr);
        rasterizer.setScalingMode(Rasterization::PointScalingMode::Bipolar);
        rasterizer.prepare(
                Rasterization::VoiceRasterizerPreparation::forMesh(
                        *const_cast<Mesh*>(core.configuration->mesh.get())),
                { &state });
        const int buffer = core.varyingScratchBuffer(envelopes);
        if (buffer >= 0) {
            prepareVariants(buffer, laneCount, maximumFrameSize);
        } else {
            cachedFrame.resize(maximumFrameSize);
            cachedFrame.zero();
        }
        reset();
        return true;
    }

    void reset() override {
        cachedFrameSize = 0;
        core.reset();
        state.reset();
        rasterizer.orphanOldVerts();
    }

    void setVoiceLifecycleSeeds(
            uint32_t timeSeed,
            uint32_t,
            uint32_t) override {
        rasterizer.updateOffsetSeeds(
                (int) core.configuration->guideAssignmentCount,
                GuideCurveProvider::tableSize,
                Rasterization::GuideCurveSeed::voiceLifecycle(timeSeed));
    }

    FrameResult render(
            const SpectralFrameSourceRenderRequest& request,
            Buffer<float> left,
            Buffer<float> right) override {
        if (!request.refreshTimeSource && cachedFrameSize == request.frameSize) {
            if (hasVariants()) {
                copyVariant(0, left, right);
                return FrameResult::Held;
            }
            const auto frame = cachedFrame.withSize(request.frameSize);
            frame.copyTo(left);
            frame.copyTo(right);
            return FrameResult::Held;
        }
        const MorphPosition morph = core.resolveMorph(request);
        if (!core.configuration->enabled) {
            left.zero();
            right.zero();
        } else {
            const int noiseSeed = request.random->nextInt(GuideCurveProvider::tableSize);
            if (hasVariants()) {
                renderPositions(*request.cycleEnvelopes, morph, request.frameSize,
                        [&](const MorphPosition& position, Buffer<float> samples) {
                            renderEnabled(request, position, noiseSeed, samples);
                        });
                copyVariant(0, left, right);
            } else {
                renderEnabled(request, morph, noiseSeed, left);
                CycleDsp::ScopedSourceRenderStage copyStage(
                        request.performance, CycleDsp::SourceRenderStage::StereoCopy);
                left.copyTo(right);
            }
        }
        if (!hasVariants()) {
            left.copyTo(cachedFrame.withSize(request.frameSize));
        }
        cachedFrameSize = request.frameSize;
        return FrameResult::Rendered;
    }

    bool isTimeSource() const override { return true; }
    bool hasActiveSpectralMesh() const override { return false; }

private:
    void renderEnabled(
            const SpectralFrameSourceRenderRequest& request,
            const MorphPosition& morph,
            int noiseSeed,
            Buffer<float> left) {
        CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
                rasterizer,
                {
                        const_cast<Mesh*>(core.configuration->mesh.get()),
                        morph,
                        0.f,
                        noiseSeed
                },
                left,
                request.performance);
        core.captureRaster(request, morph, left);
        {
            CycleDsp::ScopedSourceRenderStage gainStage(
                    request.performance, CycleDsp::SourceRenderStage::Gain);
            left.mul(core.configuration->gain);
        }
    }

    int cachedFrameSize {};
    PreparedSourceCore core;
    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    ScopedAlloc<float> cachedFrame;
};

class SpectralMeshSourceRenderer final : public SpectralFrameSourceRenderer {
public:
    bool prepare(
            const GraphExecutionPlan& plan,
            const GraphExecutionStep& step,
            int maximumFrameSize,
            const PreparedCycleEnvelopeBank* envelopes,
            int laneCount) {
        if (!core.prepare(plan, step)) {
            return false;
        }
        auto* mesh = const_cast<Mesh*>(core.configuration->mesh.get());
        activeMesh = core.configuration->enabled
                && mesh->hasEnoughCubesForCrossSection();
        rasterizer.setDimensionality(
                core.configuration->dimensionCount, core.configuration->staticSlice.get());
        rasterizer.setGuideCurveProvider(core.configuration->guideCurveProvider.get());
        rasterizer.setDeltaOverlay(core.configuration->deltaOverlay);
        rasterizer.prepare(
                mesh,
                core.configuration->morph,
                core.configuration->primaryViewAxis,
                false,
                core.outputDomain);
        rasterizer.prepareSampling((size_t) maximumFrameSize);
        segmentHints.resize((size_t) maximumFrameSize / 2);
        const int buffer = core.varyingScratchBuffer(envelopes);
        if (buffer >= 0) {
            prepareVariants(buffer, laneCount, maximumFrameSize / 2 + 1);
        }
        if (core.configuration->phaseVelocity && core.outputDomain == PortDomain::SpectralPhaseSignal) {
            phaseAccumulators.resize(hasVariants() ? (size_t) laneCount : 1);
            for (auto& accumulator : phaseAccumulators) {
                accumulator.prepare((size_t) maximumFrameSize / 2 + 1);
            }
        }
        reset();
        return true;
    }

    void reset() override {
        core.reset();
        for (auto& accumulator : phaseAccumulators) {
            accumulator.reset();
        }
        previousVoiceSamplePosition = 0.0;
        hasPreviousFrame = false;
    }

    void setVoiceLifecycleSeeds(
            uint32_t,
            uint32_t magnitudeSeed,
            uint32_t phaseSeed) override {
        rasterizer.setVoiceLifecycleSeed(
                core.outputDomain == PortDomain::SpectralPhaseSignal
                        ? phaseSeed
                        : magnitudeSeed,
                1);
    }

    FrameResult render(
            const SpectralFrameSourceRenderRequest& request,
            Buffer<float> left,
            Buffer<float> right) override {
        const MorphPosition morph = core.resolveMorph(request);
        if (!core.configuration->enabled) {
            left.zero();
            right.zero();
            if (core.configuration->phaseVelocity
                    && core.outputDomain == PortDomain::SpectralPhaseSignal) {
                previousVoiceSamplePosition = request.voiceSamplePosition;
                hasPreviousFrame = true;
            }
            return FrameResult::Rendered;
        }
        const int noiseSeed = request.random->nextInt(GuideCurveProvider::tableSize);
        if (hasVariants()) {
            renderPositions(*request.cycleEnvelopes, morph, left.size(),
                    [&](const MorphPosition& position, Buffer<float> samples) {
                        rasterize(request, position, noiseSeed, samples);
                    });
            if (!phaseAccumulators.empty()) {
                integrateVariants(request, left.size());
            }
            copyVariant(0, left, right);
            return FrameResult::Rendered;
        }
        rasterize(request, morph, noiseSeed, left);
        if (!phaseAccumulators.empty()) {
            phaseAccumulators.front().integrate(left, elapsedSeconds(request));
        }
        CycleDsp::ScopedSourceRenderStage copyStage(
                request.performance, CycleDsp::SourceRenderStage::StereoCopy);
        left.copyTo(right);
        return FrameResult::Rendered;
    }

    bool isTimeSource() const override { return false; }
    bool hasActiveSpectralMesh() const override { return activeMesh; }

private:
    void rasterize(
            const SpectralFrameSourceRenderRequest& request,
            const MorphPosition& morph,
            int noiseSeed,
            Buffer<float> output) {
        {
            CycleDsp::ScopedSourceRenderStage rasterStage(
                    request.performance, CycleDsp::SourceRenderStage::Rasterization);
            rasterizer.setFrequencyMidiNote(
                    request.midiNote + LogRegionMapping::legacyMidiNoteBias);
            rasterizer.setMorphPosition(morph);
            rasterizer.rasterizePrepared(
                    noiseSeed,
                    request.performance == nullptr ? nullptr : &request.performance->waveform,
                    request.activeHarmonicCount);
        }
        CycleDsp::ScopedSourceRenderStage samplingStage(
                request.performance, CycleDsp::SourceRenderStage::Sampling);
        output.zero();
        rasterizer.renderPreparedHarmonicsInto(
                output.section(1, output.size() - 1),
                { segmentHints.data(), (int) segmentHints.size() });
        samplingStage.finish();
        core.captureRaster(request, morph, output);
        applyGainAndPhase(request, output);
    }

    void applyGainAndPhase(
            const SpectralFrameSourceRenderRequest& request,
            Buffer<float> output) {
        CycleDsp::ScopedSourceRenderStage gainStage(
                request.performance, CycleDsp::SourceRenderStage::Gain);
        output.mul(core.configuration->gain);
        if (core.outputDomain != PortDomain::SpectralPhaseSignal) {
            return;
        }
        output.mul(CycleDsp::SpectralLayerCore::phaseOffsetScale(
                core.configuration->range) * MathConstants<float>::twoPi);
        for (int channel = 0; channel < 2; ++channel) {
            request.capture->capture(
                    CycleDsp::SpectralStage::PhaseOperand,
                    channel,
                    output.section(1, request.activeHarmonicCount));
        }
        output.section(1, output.size() - 1).mul(
                request.phaseHarmonicScale.withSize(output.size() - 1));
    }

    double elapsedSeconds(const SpectralFrameSourceRenderRequest& request) {
        const double sampleRate = request.context != nullptr ? request.context->timing.sampleRate : 44100.0;
        const double seconds = hasPreviousFrame && sampleRate > 0.0
                ? std::max(0.0, request.voiceSamplePosition - previousVoiceSamplePosition) / sampleRate
                : 0.0;
        previousVoiceSamplePosition = request.voiceSamplePosition;
        hasPreviousFrame = true;
        return seconds;
    }

    void integrateVariants(const SpectralFrameSourceRenderRequest& request, int count) {
        const double seconds = elapsedSeconds(request);
        // Visit followers first so they read the velocity before its owner integrates it.
        for (int i = (int) variants.size() - 1; i >= 0; --i) {
            auto samples = variants[(size_t) i].samples.withSize(count);
            if (variantFor(i) != i) {
                variants[(size_t) variantFor(i)].samples.withSize(count).copyTo(samples);
            }
            phaseAccumulators[(size_t) i].integrate(samples, seconds);
        }
        retainDistinctOutputs(count);
    }

    bool activeMesh {};
    bool hasPreviousFrame {};
    double previousVoiceSamplePosition {};
    PreparedSourceCore core;
    TrimeshBlockwiseDsp rasterizer;
    std::vector<TrimeshPhaseAccumulator> phaseAccumulators;
    std::vector<int> segmentHints;
};

}

std::unique_ptr<SpectralFrameSourceRenderer> SpectralFrameSourceRenderer::create(
        const GraphExecutionPlan& plan,
        const GraphExecutionStep& step,
        int maximumFrameSize,
        const PreparedCycleEnvelopeBank* envelopes,
        int laneCount) {
    if (step.outputs.empty()) {
        return {};
    }
    if (Curve::table == nullptr) {
        Curve::calcTable();
    }
    if (step.outputs.front().domain == PortDomain::TimeSignal) {
        auto source = std::make_unique<TimeFrameSourceRenderer>();
        if (!source->prepare(plan, step, maximumFrameSize, envelopes, laneCount)) {
            return {};
        }
        return source;
    }
    auto source = std::make_unique<SpectralMeshSourceRenderer>();
    if (!source->prepare(plan, step, maximumFrameSize, envelopes, laneCount)) {
        return {};
    }
    return source;
}

}
