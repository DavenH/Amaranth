#pragma once

#include "../Array/ScopedAlloc.h"

class SingletonRepo;

// One-way oscillator and IR rendering uses the original windowed-sinc
// kernel, including Cycle's periodic tail wrap and voice release history.
class FirDecimator {
public:
    explicit FirDecimator(int kernelSize = 32);
    explicit FirDecimator(SingletonRepo* repo, int kernelSize = 32);

    void resetDelayLine();
    void setOversampleFactor(int factor);

    /**
     * Samples down by `oversampleFactor`, first filtering at the Nyquist frequency.
     */
    void sampleDown(Buffer<float> src, Buffer<float> dest, bool wrapTail = false);

    // Streaming integer-ratio input. Evaluate only the samples retained by decimation.
    void decimateBlock(Buffer<float> source, Buffer<float> output);

    int getLatencySamples();

    Buffer<float> getMemoryBuffer(int size);
    Buffer<float> getTail();

    void setMemoryBuffer(const Buffer<float>& buffer) { memoryBuf = buffer; }
    int getOversampleFactor() const { return oversampleFactor; }

private:
    void filter(Buffer<float> samples);
    Buffer<float> prependHistory(Buffer<float> samples);

    int phase {};
    int oversampleFactor { 1 };
    Buffer<float> memoryBuf;
    ScopedAlloc<float> firTaps;
    ScopedAlloc<float> firDownDly;
    ScopedAlloc<float> inputScratch;
#ifdef USE_ACCELERATE
    ScopedAlloc<float> outputScratch;
#elif defined(USE_IPP)
    ScopedAlloc<Int8u> stateDownBuf;
    ScopedAlloc<Int8u> workBuffDown;
    IppsFIRSpec_32f* filterDownState {};
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FirDecimator)
};
