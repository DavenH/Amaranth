#include "FirDecimator.h"

#ifdef USE_ACCELERATE
#define VIMAGE_H
#include <Accelerate/Accelerate.h>
#endif

namespace {
constexpr int partitionSize = 1024;
}

FirDecimator::FirDecimator(int kernelSize) :
        firTaps    (2 * kernelSize)
    ,   firDownDly (firTaps.size()) {
    resetDelayLine();
  #ifdef USE_ACCELERATE
    inputScratch.resize(partitionSize + firTaps.size() - 1);
    outputScratch.resize(partitionSize);
  #elif defined(USE_IPP)
    int buffSize, specSize;
    ippsFIRSRGetSize(firTaps.size(), ipp32f, &specSize, &buffSize);
    stateDownBuf.resize(specSize);
    workBuffDown.resize(buffSize);
    filterDownState = reinterpret_cast<IppsFIRSpec_32f*>(stateDownBuf.get());
  #endif
}

void FirDecimator::sampleDown(Buffer<float> src, Buffer<float> dest, bool wrapTail) {
    if (oversampleFactor == 1) {
        src.copyTo(dest);
        return;
    }

    for (int pos = 0; pos < src.size(); pos += partitionSize) {
        const int count = jmin(src.size() - pos, partitionSize);
        auto input = src.section(pos, count);
        auto output = dest.section(pos / oversampleFactor, count / oversampleFactor);
        filter(input);
        phase = output.downsampleFrom(input, oversampleFactor, phase);
    }

    if (wrapTail) {
        int produced = 0;
        auto temp = memoryBuf.withSize(firDownDly.size());
        auto tail = memoryBuf.section(firDownDly.size(), firDownDly.size());
        tail.zero();
        filter(tail);
        phase = temp.downsampleFrom(tail, oversampleFactor, phase, &produced);
        dest.withSize(jmin(produced, dest.size())).add(temp.withSize(produced));
    }
}

void FirDecimator::filter(Buffer<float> samples) {
  #ifdef USE_ACCELERATE
    const int history = firTaps.size() - 1;
    auto input = inputScratch.withSize(history + samples.size());
    auto output = outputScratch.withSize(samples.size());
    firDownDly.withSize(history).copyTo(input);
    samples.copyTo(input + history);
    vDSP_conv(input, 1, firTaps, 1, output, 1, output.size(), firTaps.size());
    input.offset(samples.size()).withSize(history).copyTo(firDownDly);
    output.copyTo(samples);
  #elif defined(USE_IPP)
    ippsFIRSR_32f(samples, samples, samples.size(), filterDownState, firDownDly, firDownDly, workBuffDown);
  #endif
}

void FirDecimator::setOversampleFactor(int factor) {
    if (oversampleFactor == factor) {
        return;
    }
    oversampleFactor = factor;
    resetDelayLine();
    if (factor == 1) {
        return;
    }
    const double relativeFreq = 0.5 / (double) oversampleFactor;

  #ifdef USE_IPP
    int buffSize;
    ippsFIRGenGetBufferSize(firTaps.size(), &buffSize);
    ScopedAlloc<Int8u> buffer(buffSize);

    ScopedAlloc<Float64> tempTaps(firTaps.size());
    ippsFIRGenLowpass_64f(relativeFreq, tempTaps, firTaps.size(), ippWinBlackman, ippTrue, buffer);
    VecOps::convert(tempTaps, firTaps);

    ippsFIRSRInit_32f(firTaps, firTaps.size(), ippAlgAuto, filterDownState);
  #else
    ScopedAlloc<Float32> windowMem(firTaps.size());
    VecOps::sinc(firTaps, windowMem, (float) relativeFreq);
  #endif
}

void FirDecimator::resetDelayLine() {
    phase = 0;
    firDownDly.zero();
}

Buffer<float> FirDecimator::getTail() {
    return firDownDly;
}

int FirDecimator::getLatencySamples() {
    return oversampleFactor > 1 ? firTaps.size() / oversampleFactor : 0;
}

Buffer<float> FirDecimator::getMemoryBuffer(int size) {
    return memoryBuf.withSize(size);
}
