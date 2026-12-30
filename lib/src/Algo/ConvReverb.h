#pragma once
#include "FFT.h"
#include "../Array/StereoBuffer.h"
#include "../Util/MicroTimer.h"

#include <vector>

using std::vector;

class BlockConvolver {
public:
    BlockConvolver();
    void init(int sizeOfBlock, int kernelSize, float decay);
    void init(int sizeOfBlock, const Buffer<float>& kernel);
    void process(const Buffer<float>& input, Buffer<float> output);
    void reset();

    int getBlockSize() const { return blockSize; }

private:
    void init(int sizeOfBlock, const Buffer<float>& kernel, bool useNoise);
    void clearHistory();
    void accumulateHistory(int samples);

    bool useNoise, active;
    int blockSize, numBlocks, currSegment, inputBufferPos;
    int historySize {};
    int accumulated {};
    unsigned seed;
    float noiseDecay;

    Random random;
    Transform fft;

    ScopedAlloc<float> memory;
    ScopedAlloc<Complex32> cplxMemory;

    Buffer<float>       fftBuffer, overlapBuffer, inputBuffer, decayLevels;
    struct Partition {
        Buffer<Complex32> data;
        int size {};

        void transform(Transform& fft, Buffer<float> samples);
        void inverse(Transform& fft, Buffer<float> samples) const;
        void addProduct(const Partition& a, const Partition& b);

      #ifdef USE_ACCELERATE
        DSPSplitComplex split() const;
      #endif
    };

    Partition sumBuffer, convBuffer;
    vector<Partition> inputBlocks, kernelBlocks;

    Complex32 baseNoiseLevel;

    friend class ConvReverb;
};

class ConvReverb {
public:
    int tailInputPos;
    int headBlockSize, tailBlockSize;

    ConvReverb();

    void init(int headSize, int tailSize, const Buffer<float>& kernel);
    void clearHistory();
    void process(const Buffer<float>& input, Buffer<float> output);
    static void basicConvolve(Buffer<float> input, Buffer<float> response, Buffer<float> output);
    void reset();
    void test();
    void test(int inputSize, int irSize, int headSize, int tailSize, int bufferSize, bool refCheck, bool useTwoStage);
private:
    int headClocks, tailClocksA, tailClocks;

    float wetLevel, dryLevel;

    BlockConvolver  headConvolver, neckConvolver, tailConvolver;
    StereoBuffer    outBuffer;
    MicroTimer      timer;

    Buffer<float>   kernel;
    Buffer<float>   tailOutput, tailPrecalc;
    Buffer<float>   neckOutput, neckPrecalc;
    Buffer<float>   neckInput;

    ScopedAlloc<float> memory;
};
