#include <Audio/StereoGain.h>

#include "Processor.h"

namespace Effects {

class Balance final : public Processor {
public:
    Balance() : Processor(2, {
        { "gain", "Gain", " dB", silence, 12, 0, 0.1f, 4.f },
        { "pan", "Pan", "%", -100, 100, 0, 1 }
    }) {
        program("Default", {});
        program("Trim 6 dB", { { "gain", -6 } });
        program("Trim 12 dB", { { "gain", -12 } });
        program("Boost 3 dB", { { "gain", 3 } });
        program("Hard Left", { { "pan", -100 } });
        program("Half Left", { { "pan", -50 } });
        program("Half Right", { { "pan", 50 } });
        program("Hard Right", { { "pan", 100 } });
    }

    int plotHeight() const override { return 0; }
    double getTailLengthSeconds() const override { return 0; }

    void prepareToPlay(double rate, int) override {
        for (auto& gain : gains) {
            gain.reset(rate, 0.01);
        }
        reset();
    }

    void reset() override {
        const auto targets = channelGains();
        for (int ch = 0; ch < 2; ++ch) {
            gains[ch].setCurrentAndTargetValue(targets[ch]);
        }
    }

    void process(AudioBuffer<float>& audio) override {
        const auto targets = channelGains();
        for (int ch = 0; ch < 2; ++ch) {
            gains[ch].setTargetValue(targets[ch]);
            gains[ch].applyGain(audio.getWritePointer(ch), audio.getNumSamples());
        }
    }

private:
    std::array<float, 2> channelGains() const {
        // Host normalization can put the 0 dB stop a few millionths above unity.
        const float db = roundToInt(value(0) * 10.f) * 0.1f;
        return Amaranth::stereoGain(Decibels::decibelsToGain(db, silence), value(1) * 0.01f);
    }

    static constexpr float silence = -96.f;
    std::array<LinearSmoothedValue<float>, 2> gains;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Balance(); }
