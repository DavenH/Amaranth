#include "Runtime/SpectralOscillatorFrameRenderer.h"

#include "Graph/NodeParameterMap.h"
#include "Nodes/Guide/GuideCurveSnapshotProvider.h"
#include "Runtime/AudioPerformanceMetrics.h"
#include "Runtime/OscillatorRegionPlanView.h"
#include "Runtime/PreparedTrimeshMorphBinding.h"
#include "Runtime/SpectralFrameGraphCombiner.h"

#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Util/LogRegionMapping.h>

namespace CycleV2 {

namespace {

bool supportedRole(AudioModuleRole role) {
    return role == AudioModuleRole::MeshSource
            || role == AudioModuleRole::WaveSource
            || role == AudioModuleRole::SpectralLayer
            || role == AudioModuleRole::Fft
            || role == AudioModuleRole::Ifft
            || role == AudioModuleRole::Add
            || role == AudioModuleRole::Multiply;
}

bool sourceRole(AudioModuleRole role) {
    return role == AudioModuleRole::MeshSource
            || role == AudioModuleRole::WaveSource;
}

}

bool SpectralOscillatorFrameRenderer::supports(
        const GraphExecutionPlan& plan,
        const OscillatorRegionPlan& region) {
    const OscillatorRegionPlanView regionView(plan, region);
    if (region.strategy != OscillatorExecutionStrategy::SharedSpectralFrame
            || !regionView.isValid()) {
        return false;
    }

    for (const int stepIndex : region.stepIndices) {
        if (!supportedRole(plan.steps[(size_t) stepIndex].audioRole)) {
            return false;
        }
    }

    for (const int stepIndex : region.stepIndices) {
        const auto& step = plan.steps[(size_t) stepIndex];
        if (sourceRole(step.audioRole)) {
            if (!PreparedTrimeshMorphBinding::supports(plan, step)) {
                return false;
            }
            continue;
        }
        const bool leftInRegion = regionView.inputComesFromRegion(step, 0);
        const bool rightInRegion = regionView.inputComesFromRegion(step, 1);
        if (step.audioRole == AudioModuleRole::Add) {
            if (!leftInRegion && !rightInRegion) {
                return false;
            }
            continue;
        }
        if (!leftInRegion) {
            return false;
        }
        if ((step.audioRole == AudioModuleRole::Multiply
                    || (step.audioRole == AudioModuleRole::Ifft
                            && regionView.inputForPort(step, 1) != nullptr))
                && !rightInRegion) {
            return false;
        }
    }
    return true;
}

bool SpectralOscillatorFrameRenderer::prepare(
        const GraphExecutionPlan& plan,
        const OscillatorRegionPlan& region,
        int maximumFrameSizeToUse,
        const std::vector<NodeAudioProcessor*>& processors,
        int laneCount,
        const String& pitchEnvelopeNodeId) {
    if (!supports(plan, region)
            || !SpectralFrameTransformStage::supportsFrameSize(
                    maximumFrameSizeToUse)) {
        return false;
    }

    preparedLaneCount = laneCount;
    maximumFrameSize = maximumFrameSizeToUse;
    if (!cycleEnvelopes.prepare(
            plan,
            region,
            processors,
            laneCount,
            pitchEnvelopeNodeId)) {
        return false;
    }
    outputSlot = -1;
    hasSpectralMesh = false;
    varyingSources.clear();
    operations.clear();
    operations.reserve(region.stepIndices.size());
    const OscillatorRegionPlanView regionView(plan, region);
    std::vector<std::array<int, 2>> slotsForStep(
            plan.steps.size(),
            { -1, -1 });
    int slotCount = 0;

    for (const int stepIndex : region.stepIndices) {
        const auto& step = plan.steps[(size_t) stepIndex];
        Operation operation;
        operation.outputDomain = step.outputs.empty()
                ? PortDomain::TimeSignal
                : step.outputs.front().domain;
        for (size_t outputIndex = 0;
                outputIndex < step.outputs.size() && outputIndex < operation.outputs.size();
                ++outputIndex) {
            operation.outputs[outputIndex] = slotCount++;
            slotsForStep[(size_t) stepIndex][outputIndex] = operation.outputs[outputIndex];
        }

        const auto inputSlot = [&](int portIndex, SpectralMagnitudeTransfer& transfer) {
            const auto* input = regionView.inputForPort(step, portIndex);
            if (input == nullptr) {
                return -1;
            }
            int sourceStepIndex = input->sourceStepIndex;
            int sourceOutputIndex = input->sourceOutputIndex;
            if (input->magnitudeTransfer.isActive()) {
                transfer = resolveSpectralMagnitudeTransfer(
                        plan,
                        input->magnitudeTransfer);
                sourceStepIndex = input->magnitudeTransfer.sourceStepIndex;
                sourceOutputIndex = input->magnitudeTransfer.sourceOutputIndex;
            }
            if (sourceStepIndex < 0
                    || sourceOutputIndex < 0
                    || sourceOutputIndex >= 2) {
                return -1;
            }
            return slotsForStep[(size_t) sourceStepIndex][(size_t) sourceOutputIndex];
        };
        operation.leftInput = inputSlot(0, operation.leftTransfer);
        operation.rightInput = inputSlot(1, operation.rightTransfer);

        if (operation.outputs[0] < 0
                || (step.audioRole == AudioModuleRole::Fft
                        && operation.outputs[1] < 0)
                || (!sourceRole(step.audioRole)
                        && step.audioRole != AudioModuleRole::Add
                        && operation.leftInput < 0)
                || (step.audioRole == AudioModuleRole::Multiply
                        && operation.rightInput < 0)) {
            return false;
        }
        if (step.audioRole == AudioModuleRole::Add
                && operation.leftInput < 0
                && operation.rightInput < 0) {
            return false;
        }

        switch (step.audioRole) {
            case AudioModuleRole::MeshSource:
            case AudioModuleRole::WaveSource: {
                operation.source = SpectralFrameSourceRenderer::create(
                        plan, step, maximumFrameSize, &cycleEnvelopes, laneCount);
                if (operation.source == nullptr) {
                    return false;
                }
                if (operation.outputDomain == PortDomain::TimeSignal) {
                    operation.type = OperationType::TimeTrimesh;
                } else {
                    operation.type = OperationType::SpectralTrimesh;
                }
                if (operation.source->hasVariants()) {
                    varyingSources.push_back(operation.source.get());
                }
                hasSpectralMesh |= operation.source->hasActiveSpectralMesh();
                break;
            }
            case AudioModuleRole::Fft:      operation.type = OperationType::Fft; break;
            case AudioModuleRole::SpectralLayer: {
                const auto configuration = std::dynamic_pointer_cast<
                        const PanConfiguration>(step.configuration.value);
                if (configuration == nullptr) {
                    return false;
                }
                operation.type = OperationType::SpectralLayer;
                operation.pan = configuration->pan;
                operation.multiplicative = configuration->multiplicative;
                break;
            }
            case AudioModuleRole::Ifft:     operation.type = OperationType::Ifft; break;
            case AudioModuleRole::Add:      operation.type = OperationType::Add; break;
            case AudioModuleRole::Multiply: operation.type = OperationType::Multiply; break;
            default: return false;
        }
        operations.push_back(std::move(operation));
    }

    const auto& materialization = slotsForStep[
            (size_t) region.materializationStepIndex];
    outputSlot = materialization[0];
    if (outputSlot < 0 || slotCount <= 0) {
        return false;
    }
    heldSourceSlots.assign((size_t) slotCount, 0);
    slotMemory.resize(2 * slotCount * (maximumFrameSize + 2));
    // Cover periods down to 24 Hz at 48 kHz without touching the full
    // detuned, pitch-bent capacity of every channel.
    const int warmFrameSize = jmin(maximumFrameSize, 2048);
    slotMemory.withSize(2 * slotCount * (warmFrameSize + 2)).zero();
    const int maximumBinCount = RealFftFullPolarSpectrum::binCountForBufferSize(
            maximumFrameSize);
    if (hasVaryingScratch()) {
        std::vector<const SpectralFrameSourceRenderer*> timeSources((size_t) slotCount);
        for (auto& operation : operations) {
            if (operation.type == OperationType::TimeTrimesh && operation.source->hasVariants()) {
                timeSources[(size_t) operation.outputs[0]] = operation.source.get();
            } else if (operation.type == OperationType::Fft && timeSources[(size_t) operation.leftInput]) {
                operation.heldSpectra = std::make_unique<HeldSpectra>();
                operation.heldSpectra->source = timeSources[(size_t) operation.leftInput];
                operation.heldSpectra->storage.resize((size_t) laneCount * 2 * maximumBinCount);
            }
        }
    }
    magnitudeScratch.resize(maximumFrameSize);
    phaseScratch.resize(maximumBinCount);
    magnitudeScratch.zero();
    phaseScratch.zero();
    phaseHarmonicScale.resize(maximumBinCount - 1);
    CycleDsp::SpectralLayerCore::preparePhaseHarmonicScale(
            phaseHarmonicScale.withSize(maximumBinCount - 1));

    if (!transformStage.prepare(maximumFrameSize)) {
        return false;
    }
    reset();
    return true;
}

void SpectralOscillatorFrameRenderer::reset() {
    renderCount = 0;
    lifecycleSeedReady = false;
    cycleEnvelopes.reset();
    for (auto& operation : operations) {
        if (operation.source != nullptr) {
            operation.source->reset();
        }
    }
}

void SpectralOscillatorFrameRenderer::applyLifecycleEvent(
        const NoteLifecycleEvent& event) {
    if (event.type == NoteLifecycleType::NoteOn) {
        lifecycleSeedReady = false;
        for (auto& operation : operations) {
            if (operation.source != nullptr) {
                operation.source->reset();
            }
        }
    }
    cycleEnvelopes.applyLifecycleEvent(event);
}

bool SpectralOscillatorFrameRenderer::renderFrame(
        int frameSize,
        int midiNote,
        Buffer<float> left,
        Buffer<float> right) {
    return renderFrameInternal(
            frameSize,
            midiNote,
            nullptr,
            0,
            0,
            0,
            left,
            right,
            true);
}

bool SpectralOscillatorFrameRenderer::renderFrame(
        int frameSize,
        int midiNote,
        const PreparedOscillatorProcessContext& context,
        size_t blockSampleOffset,
        double voiceSamplePosition,
        size_t elapsedSamples,
        Buffer<float> left,
        Buffer<float> right,
        bool refreshTimeSources,
        SpectralFrameSet* targets) {
    return renderFrameInternal(
            frameSize,
            midiNote,
            &context,
            blockSampleOffset,
            voiceSamplePosition,
            elapsedSamples,
            left,
            right,
            refreshTimeSources,
            targets);
}

bool SpectralOscillatorFrameRenderer::renderFrameInternal(
        int frameSize,
        int midiNote,
        const PreparedOscillatorProcessContext* context,
        size_t blockSampleOffset,
        double voiceSamplePosition,
        size_t elapsedSamples,
        Buffer<float> left,
        Buffer<float> right,
        bool refreshTimeSources,
        SpectralFrameSet* targets) {
    Transform* transform = transformStage.transformFor(frameSize);
    if (transform == nullptr
            || frameSize > maximumFrameSize
            || left.size() != frameSize
            || right.size() != frameSize
            || outputSlot < 0) {
        left.zero();
        right.zero();
        return false;
    }

    // A size change forces every time source to refresh its held frame.
    // Pack the current frames together so the first writes use warmed pages.
    slotStride = frameSize + 2;
    prepareFrameRandom(context);
    if (context != nullptr && context->voice != nullptr) {
        cycleEnvelopes.advanceAll(
                (int) elapsedSamples,
                context->voice->controls.normalizedVoiceTimeIncrement,
                context->voice->playbackCursor);
    }
    const int bins = RealFftFullPolarSpectrum::binCountForBufferSize(frameSize);
    const int harmonics = jmin(bins - 1,
            LogRegionMapping(midiNote + LogRegionMapping::legacyMidiNoteBias).regionSize());
    SpectralFrameSourceRenderRequest request {
            frameSize, midiNote, harmonics, blockSampleOffset, voiceSamplePosition,
            elapsedSamples, refreshTimeSources, context, &cycleEnvelopes, &frameRandom,
            nullptr, nullptr, phaseHarmonicScale.withSize(bins - 1)
    };
    renderRecipe(*transform, request, { left, right }, 0);
    if (targets != nullptr && hasVaryingScratch()) {
        for (int lane = 1; lane < (int) targets->frames.size(); ++lane) {
            const int owner = matchingLane(lane);
            targets->owners[(size_t) lane] = owner;
            if (owner == lane) {
                auto& frame = targets->frames[(size_t) lane];
                renderRecipe(*transform, request,
                        { frame[0].withSize(frameSize), frame[1].withSize(frameSize) }, lane);
            }
        }
    }
    return true;
}

int SpectralOscillatorFrameRenderer::matchingLane(int lane) const {
    for (int other = 0; other < lane; ++other) {
        if (std::all_of(varyingSources.begin(), varyingSources.end(), [&](const auto* source) {
            return source->variantFor(lane) == source->variantFor(other);
        })) {
            return other;
        }
    }
    return lane;
}

void SpectralOscillatorFrameRenderer::renderRecipe(
        Transform& transform,
        SpectralFrameSourceRenderRequest request,
        StereoBuffer output,
        int lane) {
    const auto* context = request.context;
    CycleDsp::SpectralFrameCapture frameCapture(
            context != nullptr && context->voice != nullptr
                    ? context->voice->spectralStageCapture : nullptr,
            renderCount, (uint64_t) request.voiceSamplePosition, request.midiNote);
    request.capture = &frameCapture;
    const int frameSize = request.frameSize;
    const int binCount = RealFftFullPolarSpectrum::binCountForBufferSize(frameSize);
    const int activeHarmonicCount = request.activeHarmonicCount;
    const SpectralFrameGraphCombiner graphCombiner(
            frameCapture, activeHarmonicCount);
    const auto stereoSlot = [&](int index, int size) {
        return StereoBuffer(slot(index, 0, size), slot(index, 1, size));
    };
    for (auto& operation : operations) {
        const auto performanceStage = [&] {
            switch (operation.type) {
                case OperationType::TimeTrimesh:
                    return OscillatorRecipeStage::TimeSourceRendering;
                case OperationType::SpectralTrimesh:
                    return OscillatorRecipeStage::SpectralSourceRendering;
                case OperationType::Fft:
                    return OscillatorRecipeStage::ForwardTransform;
                case OperationType::Ifft:
                    return OscillatorRecipeStage::InverseTransform;
                case OperationType::SpectralLayer:
                case OperationType::Add:
                case OperationType::Multiply:
                    return OscillatorRecipeStage::GraphCombining;
            }
            return OscillatorRecipeStage::GraphCombining;
        }();
        auto* performanceCounts = context == nullptr
                ? nullptr
                : context->performanceCounts;
        AudioPerformanceMetrics::ScopedOscillatorRecipeStage measuredStage(
                performanceCounts,
                performanceStage);
        const int count = valueCount(operation.outputDomain, frameSize);
        auto leftOutput = slot(operation.outputs[0], 0, count);
        auto rightOutput = slot(operation.outputs[0], 1, count);
        switch (operation.type) {
            case OperationType::TimeTrimesh:
            case OperationType::SpectralTrimesh: {
                // All variants at this frontier share the source's noise draw and morph clock.
                if (lane != 0) {
                    if (operation.source->hasVariants()) {
                        operation.source->copyVariant(lane, leftOutput, rightOutput);
                    }
                    break;
                }
                request.performance = performanceCounts == nullptr
                        ? nullptr
                        : operation.type == OperationType::SpectralTrimesh
                                ? &performanceCounts->spectralSources
                                : &performanceCounts->timeSources;
                const auto result = operation.source->render(request, leftOutput, rightOutput);
                // Slots have one writer. Computed inputs never inherit a source's hold.
                heldSourceSlots[(size_t) operation.outputs[0]] =
                        result == SpectralFrameSourceRenderer::FrameResult::Held;
                break;
            }

            case OperationType::SpectralLayer:
                SpectralFrameGraphCombiner::applyPan(
                        operation.outputDomain,
                        slot(operation.leftInput, 0, count),
                        slot(operation.leftInput, 1, count),
                        leftOutput,
                        rightOutput,
                        operation.pan,
                        operation.multiplicative);
                break;

            case OperationType::Fft: {
                StereoBuffer magnitude(leftOutput, rightOutput);
                auto phase = stereoSlot(operation.outputs[1], binCount);
                bool held = heldSourceSlots[(size_t) operation.leftInput] != 0;
                if (operation.heldSpectra) {
                    held = operation.heldSpectra->restore(lane, held, magnitude, phase);
                }
                transformStage.forward(transform, stereoSlot(operation.leftInput, frameSize),
                        magnitude, phase, activeHarmonicCount, frameCapture, held);
                if (operation.heldSpectra && !held) {
                    operation.heldSpectra->save(lane, magnitude.left, phase.left);
                }
                break;
            }
            case OperationType::Ifft: {
                const bool mono = !operation.leftTransfer.isActive()
                        && SpectralFrameTransformStage::identicalSpectrum(
                                stereoSlot(operation.leftInput, binCount),
                                operation.rightInput < 0
                                        ? StereoBuffer {}
                                        : stereoSlot(operation.rightInput, binCount),
                                hasSpectralMesh ? activeHarmonicCount + 1 : binCount);
                for (int channel = 0; channel < 2; ++channel) {
                    auto magnitude = magnitudeScratch.withSize(binCount);
                    auto phase = phaseScratch.withSize(binCount);
                    slot(operation.leftInput, channel, binCount).copyTo(magnitude);
                    if (BinarySignalMath::applyTransfer(
                            magnitude,
                            &operation.leftTransfer,
                            (size_t) channel,
                            activeHarmonicCount)) {
                        frameCapture.capture(
                                CycleDsp::SpectralStage::MagnitudeOperand,
                                channel,
                                magnitude.section(1, activeHarmonicCount));
                    }
                    if (operation.rightInput < 0) {
                        phase.zero();
                    } else {
                        slot(operation.rightInput, channel, binCount).copyTo(phase);
                    }
                    transformStage.inverse(
                            transform,
                            magnitude,
                            phase,
                            slot(operation.outputs[0], channel, frameSize),
                            activeHarmonicCount,
                            hasSpectralMesh,
                            frameCapture,
                            channel,
                            channel == 1 && mono ? leftOutput : Buffer<float> {});
                }
                break;
            }

            case OperationType::Add:
            case OperationType::Multiply: {
                const auto operand = [&](int index, const SpectralMagnitudeTransfer& transfer) {
                    if (index < 0) {
                        return SpectralFrameOperand {};
                    }
                    // A compiled transfer points directly to the mono Trimesh before any pan layers.
                    if (transfer.isActive()) {
                        return SpectralFrameOperand { StereoBuffer(slot(index, 0, count)), &transfer };
                    }
                    return SpectralFrameOperand { stereoSlot(index, count) };
                };
                StereoBuffer scratch;
                if (operation.rightTransfer.isActive()) {
                    scratch = { magnitudeScratch.withSize(count), phaseScratch.withSize(count) };
                }
                graphCombiner.combine(
                        operation.type == OperationType::Add
                                ? BinarySignalOperation::Add
                                : BinarySignalOperation::Multiply,
                        operand(operation.leftInput, operation.leftTransfer),
                        operand(operation.rightInput, operation.rightTransfer),
                        { leftOutput, rightOutput },
                        scratch,
                        operation.outputDomain);
                break;
            }
        }
    }

    slot(outputSlot, 0, frameSize).copyTo(output.left);
    slot(outputSlot, 1, frameSize).copyTo(output.right);
    ++renderCount;
}

bool SpectralOscillatorFrameRenderer::HeldSpectra::restore(
        int lane, bool held, StereoBuffer magnitude, StereoBuffer phase) {
    const int owner = source->variantFor(lane);
    if (!held && owner == lane) {
        return false;
    }
    // Direct time sources are mono. A frame-size change forces a fresh raster.
    const int bins = magnitude.size();
    Buffer<float> spectrum(storage.data() + 2 * owner * bins, 2 * bins);
    for (int channel = 0; channel < 2; ++channel) {
        spectrum.withSize(bins).copyTo(magnitude[channel]);
        spectrum.offset(bins).copyTo(phase[channel]);
    }
    return true;
}

void SpectralOscillatorFrameRenderer::HeldSpectra::save(
        int lane, Buffer<float> magnitude, Buffer<float> phase) {
    const int bins = magnitude.size();
    Buffer<float> spectrum(storage.data() + 2 * lane * bins, 2 * bins);
    magnitude.copyTo(spectrum.withSize(bins));
    phase.copyTo(spectrum.offset(bins));
}

int SpectralOscillatorFrameRenderer::valueCount(
        PortDomain domain,
        int frameSize) {
    return domain == PortDomain::SpectralMagnitudeSignal
                    || domain == PortDomain::SpectralPhaseSignal
            ? RealFftFullPolarSpectrum::binCountForBufferSize(frameSize)
            : frameSize;
}

Buffer<float> SpectralOscillatorFrameRenderer::slot(
        int slotIndex,
        int channel,
        int valueCount) {
    return {
            slotMemory.get() + (2 * slotIndex + channel) * slotStride,
            valueCount
    };
}

void SpectralOscillatorFrameRenderer::prepareFrameRandom(
        const PreparedOscillatorProcessContext* context) {
    const bool hasDeterministicRandomSeed = context != nullptr
            && context->voice != nullptr
            && context->voice->hasDeterministicRandomSeed;
    const bool hasLifecycleSeed = context != nullptr
            && context->voice != nullptr
            && context->voice->hasLifecycleSeed;
    int64_t seed = GuideCurveSnapshotProvider::visualizationSeed(PortDomain::TimeSignal);
    if (hasDeterministicRandomSeed) {
        seed = context->voice->deterministicRandomSeed + 1;
    } else if (hasLifecycleSeed) {
        seed = context->voice->lifecycleSeed;
    }
    if (lifecycleSeedReady && frameRandomSeed == seed) {
        return;
    }

    frameRandomSeed = seed;
    lifecycleSeedReady = true;
    cycleEnvelopes.setVoiceLifecycleSeed(hasDeterministicRandomSeed
            ? context->voice->deterministicRandomSeed
            : seed);
    frameRandom.setSeed(seed);
    uint32_t timeOffsetSeed = (uint32_t) seed;
    uint32_t magnitudeOffsetSeed = (uint32_t) seed;
    uint32_t phaseOffsetSeed = (uint32_t) seed;
    if (hasDeterministicRandomSeed) {
        // Cycle 1 takes only the time-offset draw from the filter voice stream.
        // Keep the other offset translation from advancing retained layer noise.
        Random offsetRandom(seed);
        timeOffsetSeed = (uint32_t) offsetRandom.nextInt();
        magnitudeOffsetSeed = (uint32_t) offsetRandom.nextInt();
        phaseOffsetSeed = (uint32_t) offsetRandom.nextInt();
        frameRandom.nextInt();
    }
    for (auto& operation : operations) {
        if (operation.source != nullptr) {
            operation.source->setVoiceLifecycleSeeds(
                    timeOffsetSeed,
                    magnitudeOffsetSeed,
                    phaseOffsetSeed);
        }
    }
}

}
