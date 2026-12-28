#pragma once

#include <JuceHeader.h>

namespace Effects {

struct ChorusSettings {
    float rate, depth, level, cutoff, protect, body;
};

class ChorusEngine {
public:
    // Milliseconds of delay. Share the trajectories with the editor, which
    // previews a fixed time interval from the same initial phases.
    float delayMs(int voice, double cycles, float depth) const {
        static constexpr double speeds[] { 0.77, 1.13, 1.37, 0.93 };
        static constexpr double starts[] { 0.04, 0.43, 0.68, 0.21 };
        static constexpr float centres[] { 9.5f, 14.25f, 19.75f, 24.5f };
        const double phase = cycles * speeds[voice] + starts[voice];
        const float motion = 0.78f * wave(phase) + 0.22f * wave(phase * 1.739 + starts[3 - voice]);
        return centres[voice] + depth * motion;
    }

    void prepare(double rate, int frames) {
        samplesPerMs = (float) (0.001 * rate);
        const juce::dsp::ProcessSpec spec { rate, (juce::uint32) frames, 2 };
        line.setMaximumDelayInSamples(juce::roundToInt(32 * samplesPerMs));
        line.prepare(spec);
        highpass.setType(juce::dsp::FirstOrderTPTFilterType::highpass);
        highpass.prepare(spec);
        const juce::dsp::ProcessSpec mono { rate, (juce::uint32) frames, 1 };
        fast.prepare(mono);
        slow.prepare(mono);
        fast.setAttackTime(0.1f);
        fast.setReleaseTime(45.f);
        slow.setAttackTime(100.f);
        slow.setReleaseTime(180.f);
        level.reset(rate, 0.02);
        body.reset(rate, 0.02);
        protect.reset(rate, 0.02);
        depth.reset(rate, 0.3);
        cutoff.reset(rate, 0.04);
        reset();
    }

    void reset() {
        line.reset();
        highpass.reset();
        fast.reset();
        slow.reset();
        cycles = 0;
        remaining = 0;
        initial = true;
    }

    void process(juce::AudioBuffer<float>& audio, ChorusSettings settings) {
        if (initial) {
            level.setCurrentAndTargetValue(settings.level);
            body.setCurrentAndTargetValue(settings.body);
            protect.setCurrentAndTargetValue(settings.protect);
            depth.setCurrentAndTargetValue(settings.depth);
            cutoff.setCurrentAndTargetValue(settings.cutoff);
            for (int i = 0; i < 4; ++i) {
                delay[i] = samplesPerMs * delayMs(i, 0, settings.depth);
            }
            initial = false;
        }
        level.setTargetValue(settings.level);
        body.setTargetValue(settings.body);
        protect.setTargetValue(settings.protect);
        depth.setTargetValue(settings.depth);
        cutoff.setTargetValue(settings.cutoff);
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getWritePointer(1);
        for (int n = 0; n < audio.getNumSamples(); ++n) {
            if (remaining == 0) {
                advance(settings.rate);
            }
            // Suppress the attack on the way in so it cannot recur at a tap.
            const float peak = juce::jmax(std::abs(left[n]), std::abs(right[n]));
            const float onset = fast.processSample(0, peak);
            const float sustain = slow.processSample(0, peak);
            const float send = 1 - protect.getNextValue()
                    * juce::jmax(0.f, onset - sustain) / (onset + 1.e-7f);
            const float l = pair(0, left[n] * send);
            const float r = pair(1, right[n] * send);
            const float gain = level.getNextValue() * 0.5f;
            const float side = (l - r) * gain;
            const float mid = (l + r) * gain * body.getNextValue();
            left[n] += mid + side;
            right[n] += mid - side;
            --remaining;
        }
    }

private:
    float wave(double phase) const {
        return sine.processSample((float) (phase - (juce::int64) phase));
    }

    void advance(float rate) {
        constexpr int interval = 32;
        remaining = interval;
        cycles += rate * interval / (1000.0 * samplesPerMs);
        const float amount = depth.skip(interval);
        const float hz = juce::jmin(cutoff.skip(interval), 450 * samplesPerMs);
        if (hz != highpass.getCutoffFrequency()) {
            highpass.setCutoffFrequency(hz);
        }
        for (int i = 0; i < 4; ++i) {
            step[i] = (samplesPerMs * delayMs(i, cycles, amount) - delay[i]) / interval;
        }
    }

    float pair(int channel, float input) {
        line.pushSample(channel, highpass.processSample(channel, input));
        const float a = line.popSample(channel, delay[channel], false);
        const float b = line.popSample(channel, delay[channel + 2], true);
        delay[channel] += step[channel];
        delay[channel + 2] += step[channel + 2];
        return a + b;
    }

    juce::dsp::LookupTableTransform<float> sine {
        [](float t) { return std::sin(juce::MathConstants<float>::twoPi * t); }, 0.f, 1.f, 1025 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> line;
    juce::dsp::FirstOrderTPTFilter<float> highpass;
    juce::dsp::BallisticsFilter<float> fast, slow;
    juce::SmoothedValue<float> level, body, protect, depth, cutoff;
    float delay[4] {};
    float step[4] {};
    double cycles {};
    float samplesPerMs {};
    int remaining {};
    bool initial = true;
};

}
