#pragma once

#include <array>

#include "../Array/ScopedAlloc.h"

class SingletonRepo;

// One channel of streaming, linear-phase 2/4/8/16x oversampling.
// The caller supplies factor * maximumBlockSize samples of working memory.
class Oversampler {
public:
    Oversampler();
    explicit Oversampler(SingletonRepo* repo);

    void resetDelayLine();
    void setOversampleFactor(int factor);
    void setMemoryBuffer(Buffer<float> buffer) { memoryBuf = buffer; }
    int getOversampleFactor() const { return factor; }
    int getLatencySamples() const { return latency; }

    // Rebind the caller's view to the high-rate samples until stop restores it.
    void startOversamplingBlock(Buffer<float>& buffer);
    void stopOversamplingBlock();

private:
    struct Stage {
        void prepare(Buffer<float> kernel);
        void reset();
        void filter(const float* input, float* output, int count);
        void up(const float* input, float* output, int count, float* a, float* b);
        void down(const float* input, float* output, int count, float* a, float* b);

        Buffer<float> taps;
        ScopedAlloc<float> upHistory;
        ScopedAlloc<float> oddHistory;
        ScopedAlloc<float> evenHistory;
      #ifdef USE_IPP
        ScopedAlloc<Int8u> spec;
        ScopedAlloc<Int8u> work;
      #endif
    };

    std::array<Stage, 4> stages;
    ScopedAlloc<float> scratchA;
    ScopedAlloc<float> scratchB;
    int factor { 1 };
    int depth {};
    int latency {};
    Buffer<float> memoryBuf;
    Buffer<float> audioBuf;
    Buffer<float>* oversampBuf {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Oversampler)
};
