#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Curve/Curve.h>

#include "Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.h"
#include "Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.h"
#include "Runtime/PreparedOscillatorRegion.h"

namespace CycleV2 {

bool TrimeshOscillatorCycleRenderer::prepare(
        std::shared_ptr<const TrimeshConfiguration> configurationToUse,
        int laneCount) {
    if (configurationToUse == nullptr
            || configurationToUse->mesh == nullptr
            || laneCount < 1
            || laneCount > CycleDsp::maximumUnisonVoices) {
        return false;
    }
    if (Curve::table == nullptr) {
        Curve::calcTable();
    }

    configuration = std::move(configurationToUse);
    preparedLaneCount = laneCount;
    lanes = std::make_unique<LaneRasterizer[]>((size_t) laneCount);
    auto* mesh = const_cast<Mesh*>(configuration->mesh.get());
    const auto preparation = Rasterization::VoiceRasterizerPreparation::forMesh(*mesh);
    for (int laneIndex = 0; laneIndex < preparedLaneCount; ++laneIndex) {
        auto& lane = lanes[(size_t) laneIndex];
        lane.rasterizer.setGuideCurveProvider(configuration->guideCurveProvider.get());
        lane.rasterizer.setCubeResolver(
                configuration->deltaOverlay.get(),
                configuration->deltaOverlay != nullptr
                        ? &TrimeshMeshDeltaOverlay::resolveFromContext
                        : nullptr);
        lane.rasterizer.setDimensionality(
                configuration->dimensionCount, configuration->staticSlice.get(), MorphDimensions::Plane::YellowRed);
        lane.rasterizer.setCalcDepthDimensions(false);
        lane.rasterizer.setPrepareIntegrals(false);
        lane.rasterizer.setScalingMode(Rasterization::PointScalingMode::Bipolar);
        lane.rasterizer.prepare(preparation, { &lane.state });
    }
    reset();
    return true;
}

void TrimeshOscillatorCycleRenderer::reset() {
    lifecycleSeedReady = false;
    for (int laneIndex = 0; laneIndex < preparedLaneCount; ++laneIndex) {
        auto& lane = lanes[(size_t) laneIndex];
        lane.state.reset();
        lane.rasterizer.orphanOldVerts();
        lane.primed = false;
    }
}

void TrimeshOscillatorCycleRenderer::setVoiceLifecycleSeed(uint32_t seed) {
    if (lifecycleSeedReady && lifecycleSeed == seed) {
        return;
    }
    lifecycleSeed = seed;
    lifecycleSeedReady = true;
    for (int laneIndex = 0; laneIndex < preparedLaneCount; ++laneIndex) {
        lanes[(size_t) laneIndex].rasterizer.updateOffsetSeeds(
                configuration != nullptr
                        ? (int) configuration->guideAssignmentCount
                        : 0,
                GuideCurveProvider::tableSize,
                Rasterization::GuideCurveSeed::voiceLifecycle(seed));
    }
}

void TrimeshOscillatorCycleRenderer::renderCycle(
        const ChainedCycleRenderRequest& request,
        Buffer<float> left,
        Buffer<float> right) {
    renderCycleAtMorph(
            request,
            configuration != nullptr ? configuration->morph : MorphPosition(),
            0,
            left,
            right);
}

void TrimeshOscillatorCycleRenderer::renderCycleAtMorph(
        const ChainedCycleRenderRequest& request,
        const MorphPosition& morph,
        int noiseSeed,
        Buffer<float> left,
        Buffer<float> right) {
    if (configuration == nullptr
            || request.laneIndex < 0
            || request.laneIndex >= preparedLaneCount
            || left.size() != request.sampleCount
            || right.size() != request.sampleCount) {
        left.zero();
        right.zero();
        return;
    }

    auto& lane = lanes[(size_t) request.laneIndex];
    auto* performance = request.processContext != nullptr
                    && request.processContext->performanceCounts != nullptr
            ? &request.processContext->performanceCounts->timeSources
            : nullptr;
    CycleDsp::ChainedRasterizationRequest rasterRequest {
            const_cast<Mesh*>(configuration->mesh.get()),
            &lane.state,
            morph,
            request.voice.phaseCycles,
            request.angleDelta,
            noiseSeed
    };
    if (!lane.primed) {
        CycleDsp::OscillatorLaneRasterizer::prime(lane.rasterizer, rasterRequest, performance);
        lane.primed = true;
    }
    CycleDsp::OscillatorLaneRasterizer::render(lane.rasterizer, rasterRequest, left, performance);
    CycleDsp::ScopedSourceRenderStage copyStage(performance, CycleDsp::SourceRenderStage::StereoCopy);
    left.copyTo(right);
}

}
