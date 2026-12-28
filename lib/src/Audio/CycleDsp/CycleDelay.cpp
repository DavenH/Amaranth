#include "CycleDelay.h"

#include <Util/NumberUtils.h>

#include <algorithm>
#include <cmath>

namespace CycleDsp {

double delayTimeSeconds(double unitValue, double bpm, int beatsPerMeasure) {
    const double normalizedValue = std::max(0.15, unitValue);
    const double normalizedBpm = std::max(1.0, bpm);
    const int normalizedBeats = std::max(1, beatsPerMeasure);
    return normalizedBeats * normalizedValue * normalizedValue * 60.0 / normalizedBpm;
}

int delaySpinIterations(double unitValue) {
    const double normalized = std::clamp(unitValue, 0.0, 1.0);
    return 1 + (int) std::round(normalized * 11.0);
}

double delaySpinUnitValueForIterations(int iterations) {
    const int normalized = std::clamp(iterations, 1, 12);
    return (double) (normalized - 1) / 11.0;
}

float delayPan(DelayChannel channel, int index, int iterations, float spin) {
    const float pan = 0.5f + 0.49999f * spin * std::sin(index / (float) iterations * MathConstants<float>::twoPi);
    return channel == DelayChannel::Left ? std::min(1.f, 2.f * (1.f - pan)) : std::min(1.f, 2.f * pan);
}

void CycleDelay::configure(const DelayConfiguration& configurationToUse) {
    DelayConfiguration normalized = configurationToUse;
    normalized.sampleRate = std::max(1.0, normalized.sampleRate);
    normalized.delaySeconds = std::max(0.0, normalized.delaySeconds);
    normalized.spinIterations = std::max(1, normalized.spinIterations);

    if (configured && hasSameLayout(configuration, normalized)) {
        if (configuration.feedback != normalized.feedback || configuration.spin != normalized.spin
                || configuration.wet != normalized.wet) {
            updateTaps(normalized.delaySeconds, normalized.feedback, normalized.spin, normalized.wet);
        }
        return;
    }

    configuration = normalized;

    const int singleSize = std::max(
            1,
            (int) (configuration.spinIterations
                    * configuration.delaySeconds
                    * configuration.sampleRate));
    const size_t bufferSize = std::max<size_t>(
            2,
            (size_t) NumberUtils::nextPower2((unsigned) singleSize + 1));

    inputBuffer.assign(bufferSize, 0.f);
    spinStates.resize((size_t) configuration.spinIterations);
    for (auto& state : spinStates) {
        state.buffer.assign(bufferSize, 0.f);
    }
    readPosition = 0;
    configured = true;
    updateTaps(normalized.delaySeconds, normalized.feedback, normalized.spin, normalized.wet);
}

void CycleDelay::updateTaps(double seconds, float feedback, float spin, float wet) {
    const double samples = seconds * configuration.spinIterations * configuration.sampleRate;
    if (!configured || !(samples >= 0 && samples < inputBuffer.size())) {
        return;
    }
    configuration.delaySeconds = seconds;
    configuration.feedback = feedback;
    configuration.spin = spin;
    configuration.wet = wet;
    for (int spinIndex = 0; spinIndex < configuration.spinIterations; ++spinIndex) {
        auto& state = spinStates[(size_t) spinIndex];
        state.pan = delayPan(configuration.channel, spinIndex, configuration.spinIterations, spin);
        state.startingLevel = std::pow(configuration.feedback, spinIndex);
        state.inputDelaySamples = (size_t) std::max(
                0,
                (int) ((spinIndex + 1)
                        * configuration.delaySeconds
                        * configuration.sampleRate));
        state.spinDelaySamples = (size_t) std::max(
                0,
                (int) (configuration.spinIterations
                        * configuration.delaySeconds
                        * configuration.sampleRate));
    }
}

void CycleDelay::reset() {
    std::fill(inputBuffer.begin(), inputBuffer.end(), 0.f);
    for (auto& state : spinStates) {
        std::fill(state.buffer.begin(), state.buffer.end(), 0.f);
    }
    readPosition = 0;
}

void CycleDelay::process(Buffer<float> buffer) {
    if (!configured || buffer.empty() || inputBuffer.empty() || spinStates.empty()) {
        return;
    }

    const size_t inputMask = inputBuffer.size() - 1;
    const size_t spinMask = spinStates.front().buffer.size() - 1;
    const float feedbackPower = std::pow(
            configuration.feedback,
            (int) spinStates.size()) + 1e-17f;

    for (int sampleIndex = 0; sampleIndex < buffer.size(); ++sampleIndex) {
        const float input = buffer[sampleIndex];
        float wetSum = 0.f;
        const size_t writePosition = readPosition & spinMask;

        inputBuffer[readPosition & inputMask] = input;

        for (auto& state : spinStates) {
            const size_t inputPosition = (readPosition - state.inputDelaySamples) & inputMask;
            const size_t feedbackPosition = (readPosition - state.spinDelaySamples) & spinMask;
            const float delayedFeedback = feedbackPower * state.buffer[feedbackPosition] + 1e-17f;

            state.buffer[writePosition] = inputBuffer[inputPosition] + delayedFeedback;
            wetSum += state.pan * state.startingLevel * state.buffer[writePosition];
        }

        buffer[sampleIndex] = input + configuration.wet * wetSum + 1e-19f;
        ++readPosition;
    }
}

bool CycleDelay::hasSameLayout(
        const DelayConfiguration& first,
        const DelayConfiguration& second) {
    return first.sampleRate == second.sampleRate
            && first.delaySeconds == second.delaySeconds
            && first.spinIterations == second.spinIterations
            && first.channel == second.channel;
}

}
