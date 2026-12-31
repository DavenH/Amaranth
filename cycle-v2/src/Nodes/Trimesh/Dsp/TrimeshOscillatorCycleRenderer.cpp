#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Curve/Curve.h>

#include "Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.h"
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
    lanes = std::make_unique<TrimeshVoiceRasterizer[]>((size_t) laneCount);
    for (int lane = 0; lane < preparedLaneCount; ++lane) {
        lanes[(size_t) lane].prepare(*configuration);
    }
    reset();
    return true;
}

void TrimeshOscillatorCycleRenderer::reset() {
    for (int lane = 0; lane < preparedLaneCount; ++lane) {
        lanes[(size_t) lane].reset();
    }
}

void TrimeshOscillatorCycleRenderer::setVoiceLifecycleSeed(uint32_t seed) {
    for (int lane = 0; lane < preparedLaneCount; ++lane) {
        lanes[(size_t) lane].setVoiceLifecycleSeed(seed, lane);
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
    if (lane.state.callCount == 0) {
        CycleDsp::OscillatorLaneRasterizer::prime(lane.rasterizer, rasterRequest, performance);
    }
    CycleDsp::OscillatorLaneRasterizer::render(lane.rasterizer, rasterRequest, left, performance);
    CycleDsp::ScopedSourceRenderStage copyStage(performance, CycleDsp::SourceRenderStage::StereoCopy);
    left.copyTo(right);
}

}
