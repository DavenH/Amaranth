#include "Oversampler.h"

#ifdef USE_ACCELERATE
#define VIMAGE_H
#include <Accelerate/Accelerate.h>
#endif

namespace {

constexpr int phaseCapacity = 1024;

// Keep just the nonzero phase of the symmetric half-band FIR. The other
// phase is one delayed sample. Zero-pad symmetrically for integer latency
// at the original rate, then normalise interpolation to unity DC gain.
ScopedAlloc<float> designPhase(float width, int alignment) {
    auto fir = juce::dsp::FilterDesign<double>::designFIRLowpassHalfBandEquirippleMethod(width, -96);
    const int count = (int) fir->getFilterOrder() / 2 + 1;
    const int length = (count + alignment - 1) / alignment * alignment;
    ScopedAlloc<float> phase(length);
    phase.zero();
    for (int i = 0; i < count; ++i) {
        phase[i + (length - count) / 2] = (float) fir->getRawCoefficients()[2 * i];
    }
    phase.div(phase.sum());
    return phase;
}

}

Oversampler::Oversampler() {
    // At 2x protect the audio band. Higher stages have a wider transition
    // between it and the nearest image. The 54, 16 and 12 tap phases give
    // 54 + 8 + 3 = 65 base-rate samples at 8x, matching the insert latency.
    static const std::array<ScopedAlloc<float>, 4> phases {
        designPhase(0.058f, 1), designPhase(0.22f, 2), designPhase(0.30f, 4), designPhase(0.35f, 8)
    };
    int longest = 0;
    for (size_t i = 0; i < stages.size(); ++i) {
        stages[i].prepare(phases[i]);
        longest = juce::jmax(longest, phases[i].size());
    }
    scratchA.resize(phaseCapacity + longest);
    scratchB.resize(phaseCapacity + longest);
}

void Oversampler::Stage::prepare(Buffer<float> kernel) {
    taps = kernel;
    upHistory.resize(taps.size() - 1);
    oddHistory.resize(taps.size());
    evenHistory.resize(taps.size() / 2);
  #ifdef USE_IPP
    int stateBytes, workBytes;
    ippsFIRSRGetSize(taps.size(), ipp32f, &stateBytes, &workBytes);
    spec.resize(stateBytes);
    work.resize(workBytes);
    ippsFIRSRInit_32f(taps.get(), taps.size(), ippAlgDirect, reinterpret_cast<IppsFIRSpec_32f*>(spec.get()));
  #endif
    reset();
}

void Oversampler::Stage::reset() {
    upHistory.zero();
    oddHistory.zero();
    evenHistory.zero();
}

void Oversampler::Stage::filter(const float* input, float* output, int count) {
  #ifdef USE_ACCELERATE
    vDSP_conv(input, 1, taps.get(), 1, output, 1, count, taps.size());
  #elif defined(USE_IPP)
    ippsFIRSR_32f(input + taps.size() - 1, output, count,
            reinterpret_cast<IppsFIRSpec_32f*>(spec.get()), input, nullptr, work.get());
  #endif
}

void Oversampler::Stage::up(const float* input, float* output, int count, float* a, float* b) {
    const int history = upHistory.size();
    VecOps::copy(upHistory.get(), a, history);
    VecOps::copy(input, a + history, count);
    filter(a, b, count);
    VecOps::interleave<float>({ a + history - evenHistory.size(), count }, { b, count }, { output, count * 2 });
    VecOps::copy(a + count, upHistory.get(), history);
}

void Oversampler::Stage::down(const float* input, float* output, int count, float* a, float* b) {
    const int delay = evenHistory.size();
    const int history = oddHistory.size();
    VecOps::copy(evenHistory.get(), a, delay);
    VecOps::copy(oddHistory.get(), b, history);
  #ifdef USE_ACCELERATE
    DSPSplitComplex phases { a + delay, b + history };
    vDSP_ctoz(reinterpret_cast<const DSPComplex*>(input), 2, &phases, 1, count);
  #elif defined(USE_IPP)
    ippsCplxToReal_32fc(reinterpret_cast<const Ipp32fc*>(input), a + delay, b + history, count);
  #endif
    // Odd samples occur one high-rate tick after even samples. Starting
    // the FIR one pair back centres both phases on the same input time.
    filter(b, output, count);
    Buffer<float>(output, count).add({ a, count }).mul(0.5f);
    VecOps::copy(a + count, evenHistory.get(), delay);
    VecOps::copy(b + count, oddHistory.get(), history);
}

void Oversampler::resetDelayLine() {
    for (auto& stage : stages) {
        stage.reset();
    }
}

void Oversampler::setOversampleFactor(int requested) {
    if (requested == factor) {
        return;
    }
    if (requested < 1 || requested > (1 << stages.size()) || !juce::isPowerOfTwo(requested)) {
        jassertfalse;
        return;
    }
    factor = requested;
    depth = 0;
    latency = 0;
    while ((1 << depth) < factor) {
        // An L-tap phase delays each direction by L/2 lower-rate samples.
        latency += stages[depth].taps.size() >> depth;
        ++depth;
    }
    resetDelayLine();
}

void Oversampler::startOversamplingBlock(Buffer<float>& buffer) {
    if (factor == 1 || buffer.empty()) {
        return;
    }
    if (buffer.size() > memoryBuf.size() / factor) {
        jassertfalse;
        return;
    }
    audioBuf = buffer;
    oversampBuf = &buffer;
    const int chunk = 2 * phaseCapacity / factor;
    for (int pos = 0; pos < audioBuf.size(); pos += chunk) {
        const int count = juce::jmin(chunk, audioBuf.size() - pos);
        auto* dest = memoryBuf.get() + pos * factor;
        for (int i = 0; i < depth; ++i) {
            stages[i].up(i == 0 ? audioBuf.get() + pos : dest, dest, count << i, scratchA, scratchB);
        }
    }
    buffer = memoryBuf.withSize(audioBuf.size() * factor);
}

void Oversampler::stopOversamplingBlock() {
    if (!oversampBuf) {
        return;
    }
    const int chunk = 2 * phaseCapacity / factor;
    for (int pos = 0; pos < audioBuf.size(); pos += chunk) {
        const int count = juce::jmin(chunk, audioBuf.size() - pos);
        auto* src = memoryBuf.get() + pos * factor;
        for (int i = depth - 1; i >= 0; --i) {
            stages[i].down(src, i == 0 ? audioBuf.get() + pos : src, count << i, scratchA, scratchB);
        }
    }
    *oversampBuf = audioBuf;
    oversampBuf = nullptr;
}
