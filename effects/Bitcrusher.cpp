#include "MixedInsert.h"

namespace Effects {

class Bitcrusher final : public MixedInsert {
public:
    Bitcrusher() : MixedInsert({
        { "bits", "Bit depth", " bit", 2, 24, 8, 1 },
        { "reduction", "Rate reduction", "x", 1, 64, 4, 1, 0.5f }
    }) {
        program("Default", {});
        program("Four Bit", { { "bits", 4 }, { "reduction", 1 }, { "wet", 100 } });
        program("Slow Clock", { { "bits", 24 }, { "reduction", 12 }, { "wet", 100 } });
        program("Twelve Bit", { { "bits", 12 }, { "reduction", 2 }, { "wet", 100 } });
        program("Pocket Sampler", { { "bits", 8 }, { "reduction", 6 }, { "wet", 85 } });
        program("Broken Radio", { { "bits", 5 }, { "reduction", 15 }, { "wet", 70 } });
        program("Two Bit", { { "bits", 2 }, { "reduction", 1 }, { "wet", 35 } });
        program("Neutral", { { "wet", 0 } });
    }

    double getTailLengthSeconds() const override { return (value(1) - 1) / sampleRate; }

    void prepareWet(double rate, int) override {
        sampleRate = rate;
    }

    void resetWet() override {
        elapsed = 0;
    }

    void processWet(AudioBuffer<float>& audio) override {
        const int scale = 1 << (roundToInt(value(0)) - 1);
        const int period = roundToInt(value(1));
        const float step = 1.f / scale;
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getWritePointer(1);
        const auto quantize = [scale, step](float sample) {
            const int code = roundToInt(jlimit(-1.f, 1.f, sample) * scale);
            return jmin(code, scale - 1) * step;
        };
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            if (elapsed == 0 || elapsed >= period) {
                heldLeft = quantize(left[i]);
                heldRight = quantize(right[i]);
                elapsed = 0;
            }
            left[i] = heldLeft;
            right[i] = heldRight;
            ++elapsed;
        }
    }

private:
    std::atomic<double> sampleRate { 44100 };
    int elapsed {};
    float heldLeft {};
    float heldRight {};
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Bitcrusher(); }
