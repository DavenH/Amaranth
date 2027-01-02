#include <Array/Buffer.h>

#include "MixedInsert.h"

namespace Effects {

class RingModulator final : public MixedInsert {
public:
    RingModulator() : MixedInsert({
        { "frequency", "Carrier frequency", " Hz", 0.1f, 20000, 440, 0.1f, 0.2f }
    }) {
        program("Default", {});
        program("Tremolo", { { "frequency", 5 } });
        program("Metallic", { { "frequency", 730 }, { "wet", 100 } });
        program("Slow Pulse", { { "frequency", 1.5f }, { "wet", 35 } });
        program("Flutter", { { "frequency", 15 }, { "wet", 24 } });
        program("Robot", { { "frequency", 60 }, { "wet", 85 } });
        program("Glass", { { "frequency", 2680 }, { "wet", 32 } });
        program("Neutral", { { "wet", 0 } });
    }

    double getTailLengthSeconds() const override { return 0; }

    void prepareWet(double rate, int frames) override {
        radiansPerHz = MathConstants<double>::twoPi / rate;
        frequency.reset(rate, 0.01);
        carrier.resize(frames);
    }

    void resetWet() override {
        phase.reset();
        frequency.setCurrentAndTargetValue(value(0));
    }

    void processWet(AudioBuffer<float>& audio) override {
        frequency.setTargetValue(value(0));
        const int frames = audio.getNumSamples();
        Buffer<float> wave(carrier.data(), frames);
        for (int i = 0; i < frames; ++i) {
            wave[i] = (float) phase.advance(radiansPerHz * frequency.getNextValue());
        }
        wave.sin();
        for (int ch = 0; ch < 2; ++ch) {
            Buffer<float>(audio.getWritePointer(ch), frames).mul(wave);
        }
    }

private:
    double radiansPerHz {};
    dsp::Phase<double> phase;
    LinearSmoothedValue<float> frequency;
    std::vector<float> carrier;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::RingModulator(); }
