#include <Audio/CycleDsp/CycleDelay.h>

#include <UI/Properties/PropertySegmentedSelector.h>

#include "Processor.h"

namespace Effects {

namespace {

using namespace Amaranth::Properties;

struct Division {
    const char* label;
    double beats;
};

constexpr Division divisions[] {
    { "Free", 0 }, { "1/16", 0.25 }, { "1/8T", 1. / 3 }, { "1/8", 0.5 },
    { "1/8.", 0.75 }, { "1/4", 1 }, { "1/4.", 1.5 }, { "1/2", 2 }
};

StringArray names() {
    StringArray result;
    for (auto& division : divisions) {
        result.add(division.label);
    }
    return result;
}

std::vector<PropertySegmentOption> options() {
    std::vector<PropertySegmentOption> result;
    for (auto& division : divisions) {
        result.push_back({ division.label, division.label, division.label, {} });
    }
    return result;
}

class Timing final : public Component {
public:
    Timing(Component& editor, RangedAudioParameter& parameter) :
            attachment(parameter, [this, &editor](float index) {
                selector.setSelectedValue(divisions[(int) index].label);
                editor.repaint();
            }) {
        setInterceptsMouseClicks(false, false);
        editor.addAndMakeVisible(selector);
        selector.setBounds(88, 10, 304, 24);
        selector.onChange = [this](const String&) {
            attachment.setValueAsCompleteGesture((float) selector.selectedIndex());
        };
        attachment.sendInitialUpdate();
    }

private:
    PropertySegmentedSelector selector { options() };
    ParameterAttachment attachment;
};

}

class Delay final : public Processor {
public:
    Delay() : Processor(2, {
        { "time", "Free time", "ms", 1, 1500, 250, 0.1f, 0.5f },
        { "feedback", "Feedback", "%", 0, 90, 50 },
        { "spin", "Spin", "%", 0, 100, 70 },
        { "wet", "Echo level", "%", 0, 100, 40 },
        { "division", "Sync", "", 0, (float) std::size(divisions) - 1, 0, 1, 1, true, names() }
    }) {
        program("Default", {});
        program("Slapback", { {"time", 94}, {"feedback", 9}, {"wet", 24}, {"spin", 0} });
        program("Dotted Eighth", { {"division", 4}, {"feedback", 44}, {"spin", 42}, {"wet", 28} });
        program("Stereo Bounce", { {"division", 3}, {"feedback", 67}, {"spin", 100}, {"wet", 33} });
        program("Dub Echo", { {"division", 6}, {"feedback", 78}, {"spin", 30}, {"wet", 26} });
        program("Tight Doubler", { {"time", 21}, {"feedback", 18}, {"spin", 100}, {"wet", 31} });
        program("Quarter Note", { {"division", 5}, {"feedback", 32}, {"spin", 0}, {"wet", 22} });
        program("Long Trails", { {"division", 7}, {"feedback", 83}, {"spin", 85}, {"wet", 16} });
        program("Neutral", { {"wet", 0} });
    }

    int editorWidth() const override { return 820; }

    double getTailLengthSeconds() const override {
        return seconds() * (1 + std::ceil(-9.21 / std::log(jmax(0.001f, value(1) * 0.01f))));
    }

    void prepareToPlay(double rate, int) override {
        for (int i = 0; i < 2; ++i) {
            CycleDsp::DelayConfiguration config;
            config.sampleRate = rate;
            config.delaySeconds = maxSeconds;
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

    std::unique_ptr<Component> createOverlay(Component& editor) override {
        return std::make_unique<Timing>(editor, *state.getParameter("division"));
    }

    int revision() const override { return roundToInt(tempo.load() * 100); }

    void process(AudioBuffer<float>& audio) override {
        if (auto* head = getPlayHead()) {
            if (auto position = head->getPosition()) {
                if (auto bpm = position->getBpm(); bpm && *bpm > 0 && std::isfinite(*bpm)) {
                    tempo = *bpm;
                }
            }
        }
        const double interval = seconds();
        for (int i = 0; i < 2; ++i) {
            channels[i].updateTaps(interval, value(1) * 0.01f, value(2) * 0.01f, value(3) * 0.01f);
            channels[i].process(Buffer<float>(audio.getWritePointer(i), audio.getNumSamples()));
        }
    }

    void draw(const Plot& plot) override {
        auto& g = plot.g;
        const auto a = plot.area;
        plot.grid(32, 16, 4, 4);
        const float centre = a.getCentreY();
        const float step = a.getWidth() / 8;
        const float height = a.getHeight() / 2;
        g.setColour(Colour(0xff384553));
        g.drawHorizontalLine((int) centre, a.getX(), a.getRight());
        float level = value(3) * 0.01f;
        for (int i = 0; i <= 8; ++i) {
            const float x = a.getX() + step * i;
            const float amplitude = i == 0 ? 1.f : level;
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
                plot.tick(i == 0 ? "Dry" : String(i * seconds(), 3) + " s", x);
            }
        }
        if (value(4) > 0) {
            plot.label(String(tempo.load(), 1) + " BPM", a.getRight() - 48, a.getY() + 10);
            plot.label(String(seconds() * 1000, 1) + " ms", a.getRight() - 48, a.getY() + 25);
        }
        plot.label("L", 35, centre - 32);
        plot.label("R", 35, centre + 32);
    }

private:
    double seconds() const {
        const auto beats = divisions[(int) value(4)].beats;
        return beats == 0 ? value(0) * 0.001 : jmin(maxSeconds, beats * 60 / tempo.load());
    }

    static constexpr double maxSeconds = 4;
    std::atomic<double> tempo { 120 };
    CycleDsp::CycleDelay channels[2];
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Delay(); }
