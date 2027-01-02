#include <Array/Buffer.h>

#include "LinkedCompressor.h"

namespace CycleDsp {

using namespace juce;

void LinkedCompressor::prepare(double sampleRate, int maximumFrames) {
    detector.prepare({ sampleRate, (uint32) maximumFrames, 1 });
    peaks.setSize(2, maximumFrames);
}

void LinkedCompressor::configure(float threshold, float ratio, float attack, float release, float makeupDb,
        float width, Amaranth::ControlBend bend) {
    curve.configure(threshold, ratio, width, bend);
    if (attack != attackMs) {
        attackMs = attack;
        detector.setAttackTime(attack);
    }
    if (release != releaseMs) {
        releaseMs = release;
        detector.setReleaseTime(release);
    }
    if (makeupDb != makeupDecibels) {
        makeupDecibels = makeupDb;
        makeup = Decibels::decibelsToGain(makeupDb);
    }
}

float LinkedCompressor::process(float* left, float* right, int frames) {
    jassert(frames <= peaks.getNumSamples());
    if (frames == 0) {
        return 1.f;
    }
    auto* levels = peaks.getWritePointer(0);
    FloatVectorOperations::abs(levels, left, frames);
    if (right != nullptr) {
        auto* other = peaks.getWritePointer(1);
        FloatVectorOperations::abs(other, right, frames);
        FloatVectorOperations::max(levels, levels, other, frames);
    }

    Buffer<float> gains(levels, frames);
    for (auto& level : gains) {
        level = detector.processSample(0, level);
    }
    // Advance the envelope even at 1:1, so a ratio edit during release
    // still sees the preceding peak.
    if (curve.ratio() == 1.f) {
        FloatVectorOperations::multiply(left, makeup, frames);
        if (right != nullptr) {
            FloatVectorOperations::multiply(right, makeup, frames);
        }
        return 1.f;
    }

    constexpr float logGainPerDb = 0.11512925465f; // ln(10) / 20
    gains.threshLT(1.e-10f).ln().mul(1.f / logGainPerDb);
    for (auto& level : gains) {
        level = curve.reduction(level);
    }
    gains.mul(-logGainPerDb).exp();
    const float minimumGain = gains.min();
    gains.mul(makeup);
    Buffer<float>(left, frames).mul(gains);
    if (right != nullptr) {
        Buffer<float>(right, frames).mul(gains);
    }
    return minimumGain;
}

}
