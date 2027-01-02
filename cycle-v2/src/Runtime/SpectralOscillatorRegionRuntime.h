#pragma once

#include "Runtime/SpectralOscillatorFrameRenderer.h"

#include <Audio/CycleDsp/FixedTimeCyclicFrameCompositor.h>
#include <Audio/CycleDsp/OscillatorLaneCore.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <Array/RingBuffer.h>
#include <Array/ScopedAlloc.h>

#include <array>
#include <cstddef>
#include <vector>

namespace CycleV2 {

class SpectralOscillatorRegionRuntime {
public:
    bool prepare(
            size_t maximumFrameCountToUse,
            int maximumCycleSamplesToUse,
            int maximumFixedFrameSizeToUse,
            double sampleRateToUse,
            const CycleDsp::UnisonVoiceLayout& layoutToUse,
            int controlIntervalSamplesToUse = 16,
            bool pitchIndependentControlToUse = false,
            int minimumFixedFrameSizeToUse = 0,
            bool varyingScratch = false,
            CycleDsp::FrameInterpolation interpolation = CycleDsp::FrameInterpolation::RaisedCosine);
    void reset();
    void setVoiceLayout(const CycleDsp::UnisonVoiceLayout& next) {
        if (layout.order == next.order) {
            layout = next;
        }
    }
    bool process(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool process(
            int midiNote,
            float velocity,
            Buffer<float> pitchEnvelope,
            Buffer<float> left,
            Buffer<float> right,
            SpectralOscillatorFrameRenderer& renderer);

private:
    struct LaneState {
        CycleDsp::ChainedCycleState clock;
        long cycleCount {};
        std::array<ReadWriteBuffer, 2> buffers;
        std::array<Buffer<float>, 2> lastLerpHalf;
        double phaseCycles {};
    };

    int fixedFrameSizeFor(int midiNote) const;
    bool initializeSharedFrames(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool refreshSharedFramesThrough(
            double cycleStart,
            size_t pitchSampleOffset,
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool renderCyclesUntilReady(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool renderMultiLaneCyclesUntilReady(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool renderLaneCycle(
            int laneIndex,
            const PreparedOscillatorProcessContext& context,
            const SpectralOscillatorFrameRenderer& renderer);
    bool processFixedTime(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool renderFixedTimeFrontier(
            uint64_t frontier,
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer);
    bool renderFrames(
            const PreparedOscillatorProcessContext& context,
            SpectralOscillatorFrameRenderer& renderer,
            int midiNote,
            size_t blockOffset,
            double position,
            size_t elapsed,
            bool refreshTimeSources);
    size_t blockSampleOffsetFor(
            uint64_t voiceSample,
            const PreparedOscillatorProcessContext& context) const;

    size_t maximumFrameCount {};
    int maximumCycleSamples {};
    int maximumFixedFrameSize {};
    int minimumFixedFrameSize {};
    int spectralFrameSize {};
    int fixedFrameSize {};
    double sampleRate { 44100.0 };
    int controlIntervalSamples { 16 };
    bool pitchIndependentControl {};
    int controlStride { 1 };
    bool initialFramesReady {};
    bool framesLatched {};
    double sharedFramePeriod {};
    double lastSharedFramePosition {};
    double nextSharedFramePosition {};
    double nextTimeSourceCycleStart {};
    uint64_t lastSharedFrameFrontier {};
    uint64_t transitionStart {};
    CycleDsp::FixedTimeFrameClock fixedTimeClock;
    std::vector<CycleDsp::FixedTimeCyclicFrameCompositor> compositors;
    CycleDsp::UnisonVoiceLayout layout;
    std::vector<LaneState> lanes;
    std::vector<SpectralFrameSet> frameHistory;
    std::vector<CycleDsp::FixedTimeCyclicFrameCompositor::CubicWeights> cubicWeights;
    Buffer<float> fadeIn;
    Buffer<float> fadeOut;
    Buffer<float> biasedFrame;
    Buffer<float> shiftedCurrentFrame;
    Buffer<float> shiftedPreviousFrame;
    Buffer<float> previousHalfFrame;
    Buffer<float> transitionWeights;
    std::array<Buffer<float>, 2> resampleScratch;
    ScopedAlloc<float> laneBufferMemory;
    ScopedAlloc<float> frameMemory;
};

}
