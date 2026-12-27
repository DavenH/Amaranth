#include <Audio/CycleDsp/CycleDelay.h>

#include "Processor.h"

namespace Effects {

class Delay final : public Processor {
public:
    Delay() : Processor("Stereo spin delay", 2, {
        { "time", "Time", "ms", 1, 1500, 250, 0.1f, 0.5f },
        { "feedback", "Feedback", "%", 0, 90, 50 },
        { "spin", "Spin", "%", 0, 100, 70 },
        { "wet", "Echo level", "%", 0, 100, 40 }
    }) {}

    double getTailLengthSeconds() const override {
        return value(0) * 0.001 * (1 + std::ceil(-9.21 / std::log(jmax(0.001f, value(1) * 0.01f))));
    }

    void prepareToPlay(double rate, int) override {
        for (int i = 0; i < 2; ++i) {
            CycleDsp::DelayConfiguration config;
            config.sampleRate = rate;
            config.delaySeconds = 1.5;
            config.channel = i == 0 ? CycleDsp::DelayChannel::Left : CycleDsp::DelayChannel::Right;
            config.spinIterations = 4;
            channels[i].configure(config);
            channels[i].reset();
        }
    }

    void reset() override {
        for (auto& channel : channels) {
            channel.reset();
        }
    }

    void process(AudioBuffer<float>& audio) override {
        for (int i = 0; i < 2; ++i) {
            channels[i].updateTaps(value(0) * 0.001, value(1) * 0.01f, value(2) * 0.01f, value(3) * 0.01f);
            channels[i].process(Buffer<float>(audio.getWritePointer(i), audio.getNumSamples()));
        }
    }

    void draw(const Plot& plot) override {
        auto& g = plot.g;
        const auto a = plot.area;
        const float centre = a.getCentreY();
        const float step = a.getWidth() / 8;
        const float height = a.getHeight() / 2;
        g.setColour(Colour(0xff384553));
        g.drawHorizontalLine((int) centre, a.getX(), a.getRight());
        float level = value(3) * 0.01f;
        for (int i = 0; i <= 8; ++i) {
            const float x = a.getX() + step * i;
            const float amplitude = i == 0 ? 1.f : level;
            g.setColour(Colour(0xff24313e));
            g.drawVerticalLine((int) x, a.getY(), a.getBottom());
            g.setColour(plot.accent(amplitude));
            const float spin = value(2) * 0.01f;
            const int index = i == 0 ? 0 : (i - 1) % 4;
            const float l = height * amplitude * CycleDsp::delayPan(CycleDsp::DelayChannel::Left, index, 4, spin);
            const float r = height * amplitude * CycleDsp::delayPan(CycleDsp::DelayChannel::Right, index, 4, spin);
            g.fillRoundedRectangle(x - 3, centre - l, 6, l + r, 2);
            if (i > 0) {
                level *= value(1) * 0.01f;
            }
            if (i % 2 == 0) {
                plot.label(i == 0 ? "Dry" : String(i * value(0) / 1000, 3) + " s", x, a.getBottom() + 17);
            }
        }
        plot.label("L", 35, centre - 32);
        plot.label("R", 35, centre + 32);
    }

private:
    CycleDsp::CycleDelay channels[2];
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Delay(); }
