#include "Runtime/ChainedOscillatorRegionRuntime.h"

#include "Runtime/AudioPerformanceMetrics.h"
#include "Runtime/PreparedOscillatorRegion.h"

#include <Util/Arithmetic.h>

#include <algorithm>

namespace CycleV2 {

bool ChainedOscillatorRegionRuntime::prepare(
        size_t maximumFrameCountToUse,
        int maximumCycleSamplesToUse,
        double sampleRateToUse,
        const CycleDsp::UnisonVoiceLayout& layoutToUse,
        int oversamplingToUse) {
    if (maximumFrameCountToUse == 0
            || !CycleDsp::OscillatorLaneCore::supportsOversampling(oversamplingToUse)
            || maximumCycleSamplesToUse <= 0
            || sampleRateToUse <= 0.0
            || layoutToUse.order < 1
            || layoutToUse.order > CycleDsp::maximumUnisonVoices) {
        return false;
    }

    maximumFrameCount = maximumFrameCountToUse;
    oversampling = oversamplingToUse;
    maximumCycleSamples = maximumCycleSamplesToUse * oversampling;
    if (oversampling > 1) {
        for (size_t channel = 0; channel < mix.size(); ++channel) {
            mix[channel].resize((int) maximumFrameCount * oversampling);
            // Keep a constant filter span in host samples across quality settings.
            decimators[channel] = std::make_unique<FirDecimator>(16 * oversampling);
            decimators[channel]->setOversampleFactor(oversampling);
        }
    }
    sampleRate = sampleRateToUse;
    layout = layoutToUse;
    lanes = std::vector<LaneState>((size_t) layout.order);
    const int laneBufferSize = (int) maximumFrameCountToUse * oversampling + maximumCycleSamples + 1;
    laneBufferMemory.resize(
            layout.order * 2 * laneBufferSize);
    scratchMemory.resize(2 * maximumCycleSamples);
    laneBufferMemory.resetPlacement();

    for (int laneIndex = 0; laneIndex < layout.order; ++laneIndex) {
        for (auto& buffer : lanes[(size_t) laneIndex].buffers) {
            buffer.setMemoryBuffer(laneBufferMemory.place(laneBufferSize));
        }
    }
    reset();
    return true;
}

void ChainedOscillatorRegionRuntime::reset() {
    for (auto& decimator : decimators) {
        if (decimator) {
            decimator->resetDelayLine();
        }
    }
    for (auto& lane : lanes) {
        lane.clock = {};
        for (auto& buffer : lane.buffers) {
            buffer.reset();
        }
    }
}

bool ChainedOscillatorRegionRuntime::process(
        const PreparedOscillatorProcessContext& context,
        OscillatorCycleRenderer& renderer) {
    const float velocity = context.velocity;
    Buffer<float> left = context.left;
    Buffer<float> right = context.right;
    if (left.size() != right.size()
            || left.empty()
            || (size_t) left.size() > maximumFrameCount
            || layout.order < 1) {
        return false;
    }

    if (oversampling > 1) {
        left = mix[0].withSize(context.left.size() * oversampling);
        right = mix[1].withSize(context.right.size() * oversampling);
    }
    left.zero();
    right.zero();
    const float level = velocity * CycleDsp::UnisonCore::voiceLevelScale(layout.order);
    for (int laneIndex = 0; laneIndex < layout.order; ++laneIndex) {
        if (!renderUntilReady(laneIndex, context, renderer)) {
            Buffer<float>(context.left).zero();
            Buffer<float>(context.right).zero();
            return false;
        }

        const uint64_t mixStartedAt = context.performanceCounts == nullptr
                ? 0
                : AudioPerformanceMetrics::timestampMicroseconds();
        auto& lane = lanes[(size_t) laneIndex];
        float leftPan {};
        float rightPan {};
        Arithmetic::getPans(layout[laneIndex].pan, leftPan, rightPan);
        left.addProduct(lane.buffers[0].read(left.size()), level * leftPan);
        right.addProduct(lane.buffers[1].read(right.size()), level * rightPan);
        lane.buffers[0].retract();
        lane.buffers[1].retract();
        if (context.performanceCounts != nullptr) {
            context.performanceCounts->mixDurationMicroseconds
                    += AudioPerformanceMetrics::timestampMicroseconds() - mixStartedAt;
            ++context.performanceCounts->mixedLaneCount;
        }
    }
    if (oversampling > 1) {
        decimators[0]->decimateBlock(left, context.left);
        decimators[1]->decimateBlock(right, context.right);
    }
    return true;
}

bool ChainedOscillatorRegionRuntime::process(
        int midiNote,
        float velocity,
        Buffer<float> pitchEnvelope,
        Buffer<float> left,
        Buffer<float> right,
        OscillatorCycleRenderer& renderer) {
    PreparedOscillatorProcessContext context;
    context.timing.sampleRate = sampleRate;
    context.midiNote = midiNote;
    context.velocity = velocity;
    context.pitchEnvelope = pitchEnvelope;
    context.left = left;
    context.right = right;
    return process(context, renderer);
}

bool ChainedOscillatorRegionRuntime::renderUntilReady(
        int laneIndex,
        const PreparedOscillatorProcessContext& context,
        OscillatorCycleRenderer& renderer) {
    auto& lane = lanes[(size_t) laneIndex];
    const int frameCount = context.left.size() * oversampling;
    while (!lane.buffers[0].hasDataFor(frameCount)) {
        // The cycle clock counts high-rate samples. Controls and event offsets stay at host rate.
        const long frontier = lane.clock.sampledFrontier / oversampling;
        const long relativeFrontier = frontier - lane.buffers[0].totalSamplesRead / oversampling;
        const int pitchIndex = context.pitchEnvelope.empty()
                ? 0
                : jlimit(0, context.pitchEnvelope.size() - 1, (int) relativeFrontier);
        const int previousCycleSamples = lane.clock.samplesThisCycle > 0
                ? (int) (frontier - (lane.clock.sampledFrontier - lane.clock.samplesThisCycle) / oversampling)
                : jmax(1, (int) (1.0 / CycleDsp::OscillatorLaneCore::angleDelta(
                        context.midiNote,
                        layout[laneIndex].detuneCents,
                        sampleRate) + 0.5));
        if (context.voice != nullptr) {
            renderer.advanceCycleEnvelopes(
                    laneIndex,
                    previousCycleSamples,
                    context.voice->controls.normalizedVoiceTimeIncrement,
                    &context);
        }
        float pitch = 0.5f;
        if (renderer.hasPitchEnvelope()) {
            pitch = renderer.pitchEnvelopeValue(laneIndex);
        } else if (!context.pitchEnvelope.empty()) {
            pitch = context.pitchEnvelope[pitchIndex];
        }
        const double angleDelta = CycleDsp::OscillatorLaneCore::angleDeltaForPitchUnit(
                context.midiPitchAt(context.blockSampleStart + (size_t) std::max(0L, relativeFrontier)),
                layout[laneIndex].detuneCents,
                pitch,
                sampleRate * oversampling);
        const double cycleStart = lane.clock.cumulativePosition / oversampling;
        CycleDsp::OscillatorLaneCore::advanceChainedCycle(lane.clock, angleDelta);
        if (lane.clock.samplesThisCycle <= 0
                || lane.clock.samplesThisCycle > maximumCycleSamples) {
            return false;
        }

        Buffer<float> cycleLeft(
                scratchMemory.get(),
                lane.clock.samplesThisCycle);
        Buffer<float> cycleRight(
                scratchMemory.get() + maximumCycleSamples,
                lane.clock.samplesThisCycle);
        cycleLeft.zero();
        cycleRight.zero();
        const uint64_t recipeStartedAt = context.performanceCounts == nullptr
                ? 0
                : AudioPerformanceMetrics::timestampMicroseconds();
        renderer.renderCycle({
                laneIndex,
                lane.clock.samplesThisCycle,
                angleDelta,
                cycleStart,
                layout[laneIndex],
                &context,
                context.blockSampleStart + (size_t) std::max<double>(
                        0.0,
                        cycleStart - context.voiceSampleStart)
        }, cycleLeft, cycleRight);
        if (context.performanceCounts != nullptr) {
            context.performanceCounts->recipeDurationMicroseconds
                    += AudioPerformanceMetrics::timestampMicroseconds() - recipeStartedAt;
            ++context.performanceCounts->recipeRenderCount;
        }
        lane.buffers[0].write(cycleLeft);
        lane.buffers[1].write(cycleRight);
    }
    return lane.buffers[1].hasDataFor(frameCount);
}

}
