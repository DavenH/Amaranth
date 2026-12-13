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

    float sample(Buffer<float> frame) const;
    float blend(Buffer<float> previous, Buffer<float> target, float weight) const;
};

PeriodicPosition positionFor(int size, double phaseCycles) {
    const double position = phaseCycles * size;
    const int index = (int) position;
    return { size - 1, index, (float) (position - index) };
}

float PeriodicPosition::sample(Buffer<float> frame) const {
    return Resampling::hermite6_3(
            fraction,
            frame[(index - 2) & mask],
            frame[(index - 1) & mask],
            frame[index & mask],
            frame[(index + 1) & mask],
            frame[(index + 2) & mask],
            frame[(index + 3) & mask]);
}

float PeriodicPosition::blend(Buffer<float> previous, Buffer<float> target, float weight) const {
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
    previousFrames = previous;
    targetFrames = target;
    const size_t bytes = size * sizeof(float);
    mono = std::memcmp(previous[0].get(), previous[1].get(), bytes) == 0
            && std::memcmp(target[0].get(), target[1].get(), bytes) == 0;
}

std::array<float, 2> FixedTimeCyclicFrameCompositor::composeStereo(
        double phaseCycles, float targetWeight) const {
    if (frameSize == 0) {
        return {};
    }
    const auto position = positionFor(frameSize, phaseCycles);
    const float weight = jlimit(0.f, 1.f, targetWeight);
    const float left = position.blend(previousFrames[0], targetFrames[0], weight);
    return { left, mono ? left : position.blend(previousFrames[1], targetFrames[1], weight) };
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
