#include <algorithm>
#include <cmath>
#include <cstring>

#include "FixedTimeCyclicFrameCompositor.h"

#include <Algo/Resampling.h>

namespace CycleDsp {

bool FixedTimeFrameClock::prepare(int intervalSamplesToUse) {
    if (intervalSamplesToUse <= 0) {
        return false;
    }

    interval = intervalSamplesToUse;
    reset();
    return true;
}

void FixedTimeFrameClock::reset() {
    frontier = (uint64_t) interval;
}

bool FixedTimeFrameClock::isFrontier(uint64_t voiceSample) const {
    return interval > 0 && voiceSample == frontier;
}

void FixedTimeFrameClock::advance() {
    frontier += (uint64_t) interval;
}

bool FixedTimeCyclicFrameCompositor::makeRaisedCosineWeights(
        int intervalSamples,
        Buffer<float> weights) {
    if (intervalSamples <= 0 || weights.size() < intervalSamples + 1) {
        return false;
    }

    auto transition = weights.withSize(intervalSamples + 1);
    const float pi = MathConstants<float>::pi;
    transition.ramp(-0.5f * pi, pi / (float) intervalSamples);
    transition.sin().add(1.f).mul(0.5f);
    transition.front() = 0.f;
    transition.back() = 1.f;
    return true;
}

namespace {

struct PeriodicPosition {
    int mask;
    int index;
    float fraction;

    Resampling::Hermite6 coefficients(Buffer<float> frame) const;
    float sample(Buffer<float> frame) const;
    float sample(const Resampling::Hermite6* table) const;

    template<typename Source>
    float blend(const Source& previous, const Source& target, float weight) const;
};

PeriodicPosition positionFor(int size, double phaseCycles) {
    const double position = phaseCycles * size;
    const int index = (int) position;
    return { size - 1, index, (float) (position - index) };
}

Resampling::Hermite6 PeriodicPosition::coefficients(Buffer<float> frame) const {
    return Resampling::hermite6Coefficients(
            frame[(index - 2) & mask],
            frame[(index - 1) & mask],
            frame[index & mask],
            frame[(index + 1) & mask],
            frame[(index + 2) & mask],
            frame[(index + 3) & mask]);
}

float PeriodicPosition::sample(Buffer<float> frame) const {
    return coefficients(frame).evaluate(fraction);
}

float PeriodicPosition::sample(const Resampling::Hermite6* table) const {
    return table[index & mask].evaluate(fraction);
}

template<typename Source>
float PeriodicPosition::blend(const Source& previous, const Source& target, float weight) const {
    const float start = sample(previous);
    if (weight == 0.f) {
        return start;
    }
    return start + weight * (sample(target) - start);
}

bool validFrameSize(int size) {
    return size > 2 && (size & (size - 1)) == 0;
}

}

float FixedTimeCyclicFrameCompositor::samplePeriodicFrame(
        Buffer<float> frame,
        double phaseCycles) {
    if (!validFrameSize(frame.size())) {
        return 0.f;
    }
    return positionFor(frame.size(), phaseCycles).sample(frame);
}

void FixedTimeCyclicFrameCompositor::renderPeriodicFrame(
        Buffer<float> frame,
        Buffer<float> output,
        double initialPhaseCycles,
        double phaseIncrement) {
    double phase = initialPhaseCycles - std::floor(initialPhaseCycles);
    for (int sample = 0; sample < output.size(); ++sample) {
        output[sample] = samplePeriodicFrame(frame, phase);
        phase += phaseIncrement;
        if (phase >= 1.0) {
            phase -= 1.0;
        }
    }
}

void FixedTimeCyclicFrameCompositor::prepare(int maximumFrameSize, size_t lookupsPerInterval) {
    frameSize = 0;
    // Only precompute when the lanes will make at least one lookup per knot on average.
    const size_t coefficientCapacity = std::min((size_t) jmax(0, maximumFrameSize), lookupsPerInterval);
    previousFrame.coefficients.resize(2 * coefficientCapacity);
    targetFrame.coefficients.resize(2 * coefficientCapacity);
}

bool FixedTimeCyclicFrameCompositor::Frame::canPrepare(int size) const {
    return (size_t) size <= coefficients.size() / 2;
}

const Resampling::Hermite6* FixedTimeCyclicFrameCompositor::Frame::channelCoefficients(
        size_t channel, int size) const {
    return coefficients.data() + (mono ? 0 : channel * size);
}

void FixedTimeCyclicFrameCompositor::Frame::update(
        const std::array<Buffer<float>, 2>& input, int size) {
    samples = input;
    mono = std::memcmp(input[0].get(), input[1].get(), size * sizeof(float)) == 0;
    if (!canPrepare(size)) {
        return;
    }

    for (size_t channel = 0; channel < (mono ? 1u : 2u); ++channel) {
        auto* table = coefficients.data() + channel * size;
        for (int i = 0; i < size; ++i) {
            const PeriodicPosition position { size - 1, i, 0.f };
            table[i] = position.coefficients(input[channel]);
        }
    }
}

void FixedTimeCyclicFrameCompositor::setFrames(
        const std::array<Buffer<float>, 2>& previous,
        const std::array<Buffer<float>, 2>& target,
        int size) {
    if (!validFrameSize(size) || size > previous[0].size() || size > previous[1].size()
            || size > target[0].size() || size > target[1].size()) {
        frameSize = 0;
        return;
    }
    frameSize = size;
    previousFrame.update(previous, size);
    targetFrame.update(target, size);
}

void FixedTimeCyclicFrameCompositor::advanceFrame(const std::array<Buffer<float>, 2>& target) {
    if (frameSize == 0 || frameSize > target[0].size() || frameSize > target[1].size()) {
        frameSize = 0;
        return;
    }
    std::swap(previousFrame, targetFrame);
    targetFrame.update(target, frameSize);
}

std::array<float, 2> FixedTimeCyclicFrameCompositor::composeStereo(
        double phaseCycles, float targetWeight) const {
    if (frameSize == 0) {
        return {};
    }
    const auto position = positionFor(frameSize, phaseCycles);
    const float weight = jlimit(0.f, 1.f, targetWeight);
    const auto blend = [&](size_t channel) {
        if (targetFrame.canPrepare(frameSize)) {
            return position.blend(previousFrame.channelCoefficients(channel, frameSize),
                    targetFrame.channelCoefficients(channel, frameSize), weight);
        }
        return position.blend(previousFrame.samples[channel], targetFrame.samples[channel], weight);
    };
    const float left = blend(0);
    return { left, previousFrame.mono && targetFrame.mono ? left : blend(1) };
}

float FixedTimeCyclicFrameCompositor::compose(const FixedTimeCyclicFrameSampleRequest& request) {
    const int size = request.previousFrame.size();
    if (!validFrameSize(size) || size != request.targetFrame.size()) {
        return 0.f;
    }
    return positionFor(size, request.phaseCycles).blend(
            request.previousFrame, request.targetFrame, jlimit(0.f, 1.f, request.targetWeight));
}

}
