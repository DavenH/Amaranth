#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "FixedTimeCyclicFrameCompositor.h"

#include "Algo/PolyphaseSinc.h"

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

std::vector<FixedTimeCyclicFrameCompositor::CubicWeights>
FixedTimeCyclicFrameCompositor::makeCubicWeights(
        FrameInterpolation interpolation, int intervalSamples) {
    if (intervalSamples <= 0 || interpolation == FrameInterpolation::RaisedCosine) {
        return {};
    }

    std::vector<CubicWeights> weights((size_t) intervalSamples + 1);
    for (int i = 0; i <= intervalSamples; ++i) {
        const float u = (float) i / (float) intervalSamples;
        const float v = 1.f - u;
        if (interpolation == FrameInterpolation::CatmullRom) {
            weights[(size_t) i] = { -0.5f * u * v * v,
                    u * (0.5f + u * (2.f - 1.5f * u)), -0.5f * u * u * v };
        } else {
            weights[(size_t) i] = { v * v * v / 6.f,
                    (1.f + 3.f * u * (1.f + u * v)) / 6.f, u * u * u / 6.f };
        }
    }
    return weights;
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

constexpr int taps = 16;
using SincTable = Amaranth::PolyphaseSinc<taps, 1024>;

const SincTable& sincTable() {
    // A doubled IFFT leaves the upper half of the table spectrum empty.
    static const auto table = [] {
        SincTable kernel;
        kernel.prepare(SincTable::Kaiser(12.5));
        return kernel;
    }();
    return table;
}

struct PeriodicPosition : SincTable::Position {
    float sample(Buffer<float> frame) const;
    float blend(Buffer<float> previous, Buffer<float> target, float weight) const;
};

PeriodicPosition positionFor(int size, double phaseCycles) {
    return { sincTable().at(phaseCycles * size) };
}

float PeriodicPosition::sample(Buffer<float> frame) const {
    const float* samples = frame.get();
    SincTable::Row wrapped;
    if (index < 0 || index + taps > frame.size()) {
        for (int i = 0; i < taps; ++i) {
            wrapped[(size_t) i] = samples[(index + i) & (frame.size() - 1)];
        }
        samples = wrapped.data();
    } else {
        samples += index;
    }
    return apply(samples);
}

float PeriodicPosition::blend(Buffer<float> previous, Buffer<float> target, float weight) const {
    const float start = sample(previous);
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

void FixedTimeCyclicFrameCompositor::prepare() {
    (void) sincTable();
}

void FixedTimeCyclicFrameCompositor::Frame::update(
        const std::array<Buffer<float>, 2>& input, int size) {
    samples = { input[0].withSize(size), input[1].withSize(size) };
    mono = std::memcmp(input[0].get(), input[1].get(), size * sizeof(float)) == 0;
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
    oldestFrame = olderFrame = previousFrame;
    targetFrame.update(target, size);
}

void FixedTimeCyclicFrameCompositor::advanceFrame(const std::array<Buffer<float>, 2>& target) {
    if (frameSize == 0 || frameSize > target[0].size() || frameSize > target[1].size()) {
        frameSize = 0;
        return;
    }
    oldestFrame = olderFrame;
    olderFrame = previousFrame;
    previousFrame = targetFrame;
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
        return position.blend(previousFrame.samples[channel], targetFrame.samples[channel], weight);
    };
    const float left = blend(0);
    return { left, previousFrame.mono && targetFrame.mono ? left : blend(1) };
}

std::array<float, 2> FixedTimeCyclicFrameCompositor::composeStereo(
        double phaseCycles, CubicWeights weights) const {
    if (frameSize == 0) {
        return {};
    }
    const auto position = positionFor(frameSize, phaseCycles);
    const auto blend = [&](size_t channel) {
        const float base = position.sample(olderFrame.samples[channel]);
        return base + weights.first * (position.sample(oldestFrame.samples[channel]) - base)
                + weights.third * (position.sample(previousFrame.samples[channel]) - base)
                + weights.fourth * (position.sample(targetFrame.samples[channel]) - base);
    };
    const float left = blend(0);
    const bool mono = oldestFrame.mono && olderFrame.mono && previousFrame.mono && targetFrame.mono;
    return { left, mono ? left : blend(1) };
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
