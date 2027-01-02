#pragma once

#include <Array/Buffer.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace CycleDsp {

enum class FrameInterpolation {
    RaisedCosine,
    CatmullRom,
    CubicBSpline
};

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
    // The second weight is implicit so equal frames reproduce exactly.
    struct CubicWeights {
        float first;
        float third;
        float fourth;
    };

    static std::vector<CubicWeights> makeCubicWeights(
            FrameInterpolation interpolation, int intervalSamples);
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

    // Warm the shared interpolation table before rendering any voices.
    static void prepare();

    // Borrows both frame pairs. Refresh after writing either pair, even in place.
    void setFrames(
            const std::array<Buffer<float>, 2>& previous,
            const std::array<Buffer<float>, 2>& target,
            int size);

    // Keep the last two borrowed frames alive for cosine, four for cubic.
    void advanceFrame(const std::array<Buffer<float>, 2>& target);
    std::array<float, 2> composeStereo(double phaseCycles, float targetWeight) const;
    std::array<float, 2> composeStereo(double phaseCycles, CubicWeights weights) const;

private:
    struct Frame {
        std::array<Buffer<float>, 2> samples;
        bool mono {};

        void update(const std::array<Buffer<float>, 2>& input, int size);
    };

    int frameSize {};
    Frame oldestFrame;
    Frame olderFrame;
    Frame previousFrame;
    Frame targetFrame;
};

}
