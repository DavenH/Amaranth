#pragma once

#include <JuceHeader.h>

namespace Effects {

struct ChorusSettings {
    float rate, depth, detune, cutoff, protect, body, level, feedback, damping;
    int groups;
};

class ChorusEngine {
public:
    static constexpr int maxGroups = 4;
    static constexpr int tapsPerGroup = 4;
    static constexpr int maxTaps = maxGroups * tapsPerGroup;

    // Milliseconds of delay. Share the trajectories with the editor, which
    // previews a fixed time interval from the same initial phases.
    float delayMs(int voice, double cycles, float depth, double seconds, float detune) const {
        struct Motion {
            float centre;
            double speed;
            double phase;
        };
        // Each row is L, R, L, R. Interleave short and long delays between
        // groups so adding voices fills the same time range.
        static constexpr Motion paths[maxTaps] {
            { 9.50f, 0.77, 0.04 }, { 14.25f, 1.13, 0.43 }, { 19.75f, 1.37, 0.68 }, { 24.50f, 0.93, 0.21 },
            { 16.43f, 1.21, 0.56 }, { 11.18f, 0.68, 0.83 }, { 23.27f, 0.87, 0.32 }, { 21.38f, 1.31, 0.96 },
            { 12.71f, 1.03, 0.76 }, { 18.40f, 1.47, 0.14 }, { 22.37f, 0.61, 0.49 }, { 9.92f, 1.17, 0.62 },
            { 24.11f, 1.41, 0.27 }, { 20.56f, 0.81, 0.89 }, { 14.96f, 1.09, 0.36 }, { 16.97f, 0.99, 0.09 }
        };
        const auto& path = paths[voice];
        const double phase = cycles * path.speed + path.phase;
        const double offset = paths[voice ^ 3].phase;
        const float motion = 0.78f * wave(phase) + 0.22f * wave(phase * 1.739 + offset);
        const float lag = path.centre + depth * motion;
        return detune == 0 ? lag : lag + detune * pairOffset(voice, seconds);
    }

    void prepare(double rate, int frames) {
        samplesPerMs = (float) (0.001 * rate);
        const juce::dsp::ProcessSpec voices { rate, (juce::uint32) frames, maxTaps };
        for (auto& line : lines) {
            line.setMaximumDelayInSamples(juce::roundToInt(32 * samplesPerMs));
            line.prepare({ rate, (juce::uint32) frames, 2 });
        }
        lowpass.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
        lowpass.prepare(voices);
        highpass.setType(juce::dsp::FirstOrderTPTFilterType::highpass);
        highpass.prepare({ rate, (juce::uint32) frames, 2 });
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
        detune.reset(rate, 0.3);
        cutoff.reset(rate, 0.04);
        damping.reset(rate, 0.04);
        feedback.reset(rate, 0.02);
        for (auto& gain : groupGain) {
            gain.reset(rate, 0.04);
        }
        reset();
    }

    void reset() {
        for (auto& line : lines) {
            line.reset();
        }
        separateFrames = 0;
        highpass.reset();
        lowpass.reset();
        returns.fill(0);
        fast.reset();
        slow.reset();
        cycles = 0;
        elapsed = 0;
        remaining = 0;
        initial = true;
    }

    void process(juce::AudioBuffer<float>& audio, ChorusSettings settings) {
        if (initial || groups != settings.groups) {
            groups = settings.groups;
            const float scale = 1.f / std::sqrt((float) groups);
            for (int i = 0; i < maxGroups; ++i) {
                const float target = i < groups ? scale : 0.f;
                if (initial) {
                    groupGain[i].setCurrentAndTargetValue(target);
                } else {
                    groupGain[i].setTargetValue(target);
                }
            }
        }
        if (initial) {
            level.setCurrentAndTargetValue(settings.level);
            body.setCurrentAndTargetValue(settings.body);
            protect.setCurrentAndTargetValue(settings.protect);
            depth.setCurrentAndTargetValue(settings.depth);
            detune.setCurrentAndTargetValue(settings.detune);
            cutoff.setCurrentAndTargetValue(settings.cutoff);
            feedback.setCurrentAndTargetValue(settings.feedback);
            damping.setCurrentAndTargetValue(settings.damping);
            for (int i = 0; i < maxTaps; ++i) {
                delay[i] = samplesPerMs * delayMs(i, 0, settings.depth, 0, settings.detune);
            }
            initial = false;
        }
        level.setTargetValue(settings.level);
        body.setTargetValue(settings.body);
        protect.setTargetValue(settings.protect);
        depth.setTargetValue(settings.depth);
        detune.setTargetValue(settings.detune);
        cutoff.setTargetValue(settings.cutoff);
        feedback.setTargetValue(settings.feedback);
        damping.setTargetValue(settings.damping);
        const bool feeding = settings.feedback != 0 || feedback.isSmoothing();
        if (feeding || separateFrames > 0) {
            if (separateFrames == 0 && elapsed != 0) {
                // All stereo lines were prepared with identical buffer and
                // vector sizes. Copy history in place once as feedback opens.
                for (int i = 1; i < (int) lines.size(); ++i) {
                    lines[i] = lines[0];
                }
            }
            // Wait for all feedback writes to leave the delay before sharing.
            separateFrames = feeding ? lines[0].getMaximumDelayInSamples() + 2
                                     : juce::jmax(0, separateFrames - audio.getNumSamples());
            processSamples<false>(audio, settings.rate, maxGroups);
            return;
        }

        int audible = maxGroups;
        while (audible > groups && groupGain[audible - 1].getCurrentValue() == 0) {
            --audible;
        }
        processSamples<true>(audio, settings.rate, audible);
    }

private:
    template<bool shared>
    void processSamples(juce::AudioBuffer<float>& audio, float rate, int count) {
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getWritePointer(1);
        for (int n = 0; n < audio.getNumSamples(); ++n) {
            if (remaining == 0) {
                advance(rate);
            }
            // Suppress the attack on the way in so it cannot recur at a tap.
            const float peak = juce::jmax(std::abs(left[n]), std::abs(right[n]));
            const float onset = fast.processSample(0, peak);
            const float sustain = slow.processSample(0, peak);
            const float send = 1 - protect.getNextValue()
                    * juce::jmax(0.f, onset - sustain) / (onset + 1.e-7f);
            const float inL = highpass.processSample(0, left[n] * send);
            const float inR = highpass.processSample(1, right[n] * send);
            const float fb = feedback.getNextValue();
            float l = 0;
            float r = 0;
            if constexpr (shared) {
                lines[0].pushSample(0, inL);
                lines[0].pushSample(1, inR);
            }
            for (int group = 0; group < count; ++group) {
                const int first = group * tapsPerGroup;
                const bool last = group == count - 1;
                const float a = tap<shared>(first, inL, fb, false);
                const float b = tap<shared>(first + 1, inR, fb, false);
                const float c = tap<shared>(first + 2, inL, fb, last);
                const float d = tap<shared>(first + 3, inR, fb, last);
                mixReturns(first, a, b, c, d);
                const float weight = groupGain[group].getNextValue();
                l += (a + c) * weight;
                r += (b + d) * weight;
            }
            // Dormant voices still follow the exact modulation trajectory.
            for (int i = count * tapsPerGroup; i < maxTaps; ++i) {
                delay[i] += step[i];
            }
            const float gain = level.getNextValue() * 0.5f;
            const float side = (l - r) * gain;
            const float mid = (l + r) * gain * body.getNextValue();
            left[n] += mid + side;
            right[n] += mid - side;
            --remaining;
        }
    }

    float wave(double phase) const {
        return sine.processSample((float) (phase - (juce::int64) phase));
    }

    // A delay slope of ln(2)/1200 changes the read speed by about one
    // cent. At 32 cents this linear approximation is within 0.3 cent.
    // Opposing ramps keep the mean delay of each pair fixed. Faster turns
    // on the outer pairs cap the added displacement at 3.11 ms.
    static float pairOffset(int voice, double seconds) {
        static constexpr double hz[maxGroups][2] {
            { 0.34, 0.37 }, { 0.67, 0.73 }, { 1.02, 1.13 }, { 1.41, 1.51 }
        };
        const int group = voice / tapsPerGroup;
        const double frequency = hz[group][voice % 2];
        const double phase = seconds * frequency + 0.19 * group + 0.33 * (voice % 2);
        const float t = (float) (phase - (juce::int64) phase);
        // Unit slope through 80% of the cycle, with quadratic turns.
        const float ramp = 0.25f - std::abs(t - 0.5f);
        const float edge = juce::jmax(0.f, std::abs(ramp) - 0.2f);
        const float rounded = ramp - std::copysign(10.f * edge * edge, ramp);
        const float sign = voice % tapsPerGroup < 2 ? 1.f : -1.f;
        constexpr float msPerSecondPerCent = 0.57762265f;
        return sign * (group + 1) * msPerSecondPerCent * rounded / (float) frequency;
    }

    void advance(float rate) {
        constexpr int interval = 32;
        remaining = interval;
        cycles += rate * interval / (1000.0 * samplesPerMs);
        elapsed += interval;
        const double seconds = elapsed / (1000.0 * samplesPerMs);
        const float width = detune.skip(interval);
        const float amount = depth.skip(interval);
        const float hz = juce::jmin(cutoff.skip(interval), 450 * samplesPerMs);
        if (hz != highpass.getCutoffFrequency()) {
            highpass.setCutoffFrequency(hz);
        }
        const float highHz = juce::jmin(damping.skip(interval), 450 * samplesPerMs);
        if (highHz != lowpass.getCutoffFrequency()) {
            lowpass.setCutoffFrequency(highHz);
        }
        for (int i = 0; i < maxTaps; ++i) {
            step[i] = (samplesPerMs * delayMs(i, cycles, amount, seconds, width) - delay[i]) / interval;
        }
    }

    template<bool shared>
    float tap(int voice, float input, float gain, bool last) {
        const int channel = voice % 2;
        auto& line = lines[shared ? 0 : voice / 2];
        if constexpr (!shared) {
            line.pushSample(channel, input + gain * returns[voice]);
        }
        const float output = line.popSample(channel, delay[voice], !shared || last);
        delay[voice] += step[voice];
        return output;
    }

    void mixReturns(int first, float a, float b, float c, float d) {
        // Each pair crosses to the other channel. The two orthogonal mixes
        // preserve energy before damping and swap the voices after two passes
        // when the delays are equal. Read all taps before writing any return.
        returns[first] = lowpass.processSample(first, 0.6f * b + 0.8f * d);
        returns[first + 2] = lowpass.processSample(first + 2, 0.8f * b - 0.6f * d);
        returns[first + 1] = lowpass.processSample(first + 1, 0.8f * a - 0.6f * c);
        returns[first + 3] = lowpass.processSample(first + 3, -0.6f * a - 0.8f * c);
    }

    juce::dsp::LookupTableTransform<float> sine {
        [](float t) { return std::sin(juce::MathConstants<float>::twoPi * t); }, 0.f, 1.f, 1025 };
    using StereoDelay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>;
    std::array<StereoDelay, maxTaps / 2> lines;
    int separateFrames {};
    juce::dsp::FirstOrderTPTFilter<float> highpass, lowpass;
    juce::dsp::BallisticsFilter<float> fast, slow;
    juce::SmoothedValue<float> level, body, protect, depth, cutoff, detune;
    juce::SmoothedValue<float> feedback, damping;
    std::array<juce::SmoothedValue<float>, maxGroups> groupGain;
    int groups {};
    std::array<float, maxTaps> returns {};
    float delay[maxTaps] {};
    float step[maxTaps] {};
    double cycles {};
    juce::int64 elapsed {};
    float samplesPerMs {};
    int remaining {};
    bool initial = true;
};

}
