#include <Audio/CycleDsp/EqualizerCore.h>

#include "Processor.h"

namespace Effects {

class Equalizer final : public Processor {
public:
    Equalizer() : Processor("Five-band parametric EQ", 3, {
        { "low", "Low shelf", "Hz", 25, 800, 100, 1, 0.5f },
        { "lowGain", "Low gain", "dB", -18, 18, 0 },
        { "input", "Input", "dB", -18, 18, 0 },
        { "bell1", "Bell 1", "Hz", 30, 16000, 300, 1, 0.3f },
        { "gain1", "Gain 1", "dB", -18, 18, 0 },
        { "q1", "Q 1", "", 0.55f, 12, 1.43f, 0.01f, 0.4f },
        { "bell2", "Bell 2", "Hz", 30, 16000, 1000, 1, 0.3f },
        { "gain2", "Gain 2", "dB", -18, 18, 0 },
        { "q2", "Q 2", "", 0.55f, 12, 1.43f, 0.01f, 0.4f },
        { "bell3", "Bell 3", "Hz", 30, 16000, 4000, 1, 0.3f },
        { "gain3", "Gain 3", "dB", -18, 18, 0 },
        { "q3", "Q 3", "", 0.55f, 12, 1.43f, 0.01f, 0.4f },
        { "high", "High shelf", "Hz", 800, 18000, 9000, 1 },
        { "highGain", "High gain", "dB", -18, 18, 0 },
        { "output", "Output", "dB", -18, 18, 0 }
    }) {}

    double getTailLengthSeconds() const override { return 0.5; }

    void prepareToPlay(double rate, int) override {
        sampleRate = rate;
        update(true);
        reset();
    }

    void reset() override { filter.clear(); }

    void process(AudioBuffer<float>& audio) override {
        update(false);
        audio.applyGain(Decibels::decibelsToGain(value(2)));
        for (int channel = 0; channel < 2; ++channel) {
            filter.process(channel, Buffer<float>(audio.getWritePointer(channel), audio.getNumSamples()));
        }
        audio.applyGain(Decibels::decibelsToGain(value(14)));
    }

    void draw(const Plot& plot) override {
        CycleDsp::EqualizerCore preview(1);
        const auto a = plot.area;
        auto& g = plot.g;
        for (int i = 0; i < 5; ++i) {
            configure(preview, i, settings(i));
        }
        for (int base : { 10, 100, 1000, 10000 }) {
            for (int tick = 2; tick < 10; ++tick) {
                const int hz = base * tick;
                if (hz < 20000) {
                    const float x = a.getX() + a.getWidth() * std::log10(hz / 20.f) / 3;
                    g.setColour(Colour(0xff202832));
                    g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
                }
            }
        }
        for (int hz : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 }) {
            const float x = a.getX() + a.getWidth() * std::log10(hz / 20.f) / 3;
            g.setColour(Colour(0xff24313e));
            g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
            plot.label(hz < 1000 ? String(hz) : String(hz / 1000) + "k", x, a.getBottom() + 17);
        }
        for (int db = -18; db <= 18; db += 3) {
            const float y = a.getCentreY() - db * a.getHeight() / 36;
            if (db % 6 == 0) {
                plot.label(String(db), 37, y);
            }
            g.setColour(Colour(db == 0 ? 0xff526473 : db % 6 == 0 ? 0xff2d3641 : 0xff1e252e));
            g.drawHorizontalLine(roundToInt(y), a.getX(), a.getRight());
        }
        drawResponse(plot, preview);
    }

private:
    using Band = std::array<float, 3>;

    Band settings(int index) const {
        return { value(index * 3), value(index * 3 + 1), value(index * 3 + 2) };
    }

    void configure(CycleDsp::EqualizerCore& eq, int i, Band band) const {
        eq.configureBand(i, sampleRate.load(), band[0], band[1], i == 0 || i == 4 ? 1.f : band[2]);
    }

    void update(bool force) {
        for (int i = 0; i < 5; ++i) {
            auto next = settings(i);
            if (force || next != previous[i]) {
                configure(filter, i, next);
                previous[i] = next;
            }
        }
    }

    void drawResponse(const Plot& plot, const CycleDsp::EqualizerCore& preview) const {
        const auto a = plot.area;
        const auto yAt = [&](double hz) {
            const float db = preview.responseDecibels(hz) + value(2) + value(14);
            return a.getCentreY() - jlimit(-18.f, 18.f, db) * a.getHeight() / 36;
        };
        Path path;
        double frequency = 20;
        const double factor = std::pow(1000., 1. / a.getWidth());
        path.startNewSubPath(a.getX(), yAt(frequency));
        for (int x = 1; x <= a.getWidth(); ++x) {
            frequency *= factor;
            path.lineTo(a.getX() + x, yAt(frequency));
        }
        plot.trace(path, a.getCentreY());
        for (int i = 0; i < 5; ++i) {
            const float hz = value(3 * i);
            const float x = a.getX() + a.getWidth() * std::log10(hz / 20.f) / 3;
            plot.g.setColour(plot.accent(0.28f + i * 0.17f));
            plot.g.fillEllipse(x - 4, yAt(hz) - 4, 8, 8);
        }
    }

    CycleDsp::EqualizerCore filter { 2 };
    Band previous[5] {};
    std::atomic<double> sampleRate { 48000 };
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Equalizer(); }
