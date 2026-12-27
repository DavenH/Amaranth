#include "LinkedCompressor.h"

namespace CycleDsp {

using namespace juce;

void LinkedCompressor::prepare(double sampleRate, int maximumFrames) {
    detector.prepare({ sampleRate, (uint32) maximumFrames, 1 });
    peaks.setSize(2, maximumFrames);
}

void LinkedCompressor::configure(float threshold, float ratio, float attack, float release, float makeupDb) {
    detector.setThreshold(threshold);
    detector.setRatio(ratio);
    detector.setAttack(attack);
    detector.setRelease(release);
    makeup = Decibels::decibelsToGain(makeupDb);
}

float LinkedCompressor::process(float* left, float* right, int frames) {
    jassert(frames <= peaks.getNumSamples());
    auto* levels = peaks.getWritePointer(0);
    FloatVectorOperations::abs(levels, left, frames);
    if (right != nullptr) {
        auto* other = peaks.getWritePointer(1);
        FloatVectorOperations::abs(other, right, frames);
        FloatVectorOperations::max(levels, levels, other, frames);
    }

    float minimumGain = 1.f;
    for (int frame = 0; frame < frames; ++frame) {
        const float peak = levels[frame];
        const float compressed = detector.processSample(0, peak);
        const float gain = peak > 0.f ? compressed / peak : 1.f;
        minimumGain = jmin(minimumGain, gain);
        left[frame] *= gain * makeup;
        if (right != nullptr) {
            right[frame] *= gain * makeup;
        }
    }
    return minimumGain;
}

}
