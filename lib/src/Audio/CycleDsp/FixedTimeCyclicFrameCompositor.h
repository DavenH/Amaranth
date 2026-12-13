#pragma once

#include <Algo/Resampling.h>
#include <Array/Buffer.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace CycleDsp {

class FixedTimeFrameClock {
public:
    bool prepare(int intervalSamplesToUse);
    void reset();
    bool isFrontier(uint64_t voiceSample) const;
    void advance();

    int intervalSamples() const { return interval; }
    uint64_t nextFrontier() const { return frontier; }

private:
    int interval {};
    uint64_t frontier {};
};

struct FixedTimeCyclicFrameSampleRequest {
    Buffer<float> previousFrame;
    Buffer<float> targetFrame;
    double phaseCycles {};
    float targetWeight {};
};

class FixedTimeCyclicFrameCompositor {
public:
    static bool makeRaisedCosineWeights(
            int intervalSamples,
            Buffer<float> weights);
    static float samplePeriodicFrame(
            Buffer<float> frame,
            double phaseCycles);
    static void renderPeriodicFrame(
            Buffer<float> frame,
            Buffer<float> output,
            double initialPhaseCycles,
            double phaseIncrement);
    static float compose(const FixedTimeCyclicFrameSampleRequest& request);

    // Allocate off the audio thread. Larger frames use direct Hermite sampling.
    void prepare(int maximumFrameSize, size_t lookupsPerInterval);

    // Borrows both frame pairs. Refresh after writing either pair, even in place.
    void setFrames(
            const std::array<Buffer<float>, 2>& previous,
            const std::array<Buffer<float>, 2>& target,
            int size);

    // Retain the old target as the previous frame. Its samples must remain unchanged.
    void advanceFrame(const std::array<Buffer<float>, 2>& target);
    std::array<float, 2> composeStereo(double phaseCycles, float targetWeight) const;

private:
    struct Frame {
        std::array<Buffer<float>, 2> samples;
        std::vector<Resampling::Hermite6> coefficients;
        bool mono {};

        void update(const std::array<Buffer<float>, 2>& input, int size);
        bool canPrepare(int size) const;
        const Resampling::Hermite6* channelCoefficients(size_t channel, int size) const;
    };

    int frameSize {};
    Frame previousFrame;
    Frame targetFrame;
};

}
