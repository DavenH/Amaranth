#include <Audio/CycleDsp/EqualizerCore.h>

#include "Processor.h"

namespace Effects {

namespace {

class EqualizerEditor final : public Component {
public:
    explicit EqualizerEditor(Processor& processor) : effect(processor) {
        for (auto& control : effect.controls) {
            handles.add(new ParameterAttachment(*effect.state.getParameter(control.id), [this](float) {
                repaint();
            }));
        }
    }

    ~EqualizerEditor() override { finish(); }

    void paint(Graphics& g) override {
        Plot plot { g, axes(), getLocalBounds().toFloat() };
        for (int i = 0; i < 5; ++i) {
            const bool hot = i == active || i == hover;
            Plot::intercept(g, point(i), hot ? Colours::white : plot.accent(0.28f + i * 0.17f), hot ? 4.f : 3.f);
        }
    }

    void mouseMove(const MouseEvent& e) override {
        hover = hit(e.position);
        setMouseCursor(hover < 0 ? MouseCursor::NormalCursor : MouseCursor::DraggingHandCursor);
        repaint();
    }

    void mouseExit(const MouseEvent&) override {
        hover = -1;
        repaint();
    }

    void mouseDown(const MouseEvent& e) override {
        finish();
        const int i = hit(e.position);
        if (i < 0) {
            return;
        }
        if (e.mods.isPopupMenu()) {
            for (int j = 3 * i; j < 3 * i + (bell(i) ? 3 : 2); ++j) {
                handles[j]->setValueAsCompleteGesture(effect.controls[j].initial);
            }
            return;
        }
        active = i;
        origin = point(i);
        down = e.position;
        precision = e.mods.isShiftDown() ? 0.1f : 1.f;
        handles[3 * i]->beginGesture();
        handles[3 * i + 1]->beginGesture();
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        if (active < 0) {
            return;
        }
        const auto p = origin + (e.position - down) * precision;
        const auto a = axes();
        const float fraction = jlimit(0.f, 1.f, (p.x - a.getX()) / a.getWidth());
        handles[3 * active]->setValueAsPartOfGesture(20.f * std::pow(1000.f, fraction));
        handles[3 * active + 1]->setValueAsPartOfGesture(36 * (a.getCentreY() - p.y) / a.getHeight());
    }

    void mouseUp(const MouseEvent&) override { finish(); }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        const int i = hit(e.position);
        if (bell(i) && !wheel.isInertial && std::abs(wheel.deltaY) > std::abs(wheel.deltaX)) {
            const int q = 3 * i + 2;
            handles[q]->setValueAsCompleteGesture(value(q) * std::exp2(wheel.deltaY));
        }
    }

private:
    static bool bell(int i) { return i > 0 && i < 4; }
    Rectangle<float> axes() const { return Plot::axes(getLocalBounds().toFloat(), 38); }
    float value(int i) const { return effect.state.getRawParameterValue(effect.controls[i].id)->load(); }

    Point<float> point(int i) const {
        const auto a = axes();
        return { a.getX() + a.getWidth() * std::log10(value(i * 3) / 20.f) / 3,
                a.getCentreY() - value(i * 3 + 1) * a.getHeight() / 36 };
    }

    int hit(Point<float> p) const {
        float nearest = 10;
        int result = -1;
        for (int i = 0; i < 5; ++i) {
            const float distance = p.getDistanceFrom(point(i));
            if (distance < nearest) {
                nearest = distance;
                result = i;
            }
        }
        return result;
    }

    void finish() {
        if (active >= 0) {
            handles[3 * active]->endGesture();
            handles[3 * active + 1]->endGesture();
            active = -1;
            repaint();
        }
    }

    Processor& effect;
    OwnedArray<ParameterAttachment> handles;
    Point<float> origin;
    Point<float> down;
    float precision {};
    int active = -1;
    int hover = -1;
};

}

class Equalizer final : public Processor {
public:
    Equalizer() : Processor(3, {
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
    }) {
        program("Default", {});
        program("Gentle Smile", { {"lowGain", 1.8f}, {"highGain", 2}, {"gain2", -1}, {"output", -1} });
        program("Remove Mud", { {"bell1", 275}, {"gain1", -3.5f}, {"q1", 0.88f}, {"low", 65}, {"lowGain", -2} });
        program("Vocal Clarity", { {"lowGain", -5}, {"gain1", -2}, {"bell3", 3200}, {"gain3", 2.4f},
                {"highGain", 1.6f}, {"output", -0.7f} });
        program("Warm Bottom", { {"low", 125}, {"lowGain", 3}, {"bell1", 370}, {"gain1", -1.5f}, {"output", -1} });
        program("Air", { {"high", 11500}, {"highGain", 4}, {"bell3", 6400}, {"gain3", -1} });
        program("Tame Harshness", { {"bell3", 3400}, {"gain3", -3}, {"q3", 1.1f}, {"highGain", -1.5f} });
        program("Telephone", { {"low", 550}, {"lowGain", -18}, {"high", 2900}, {"highGain", -18},
                {"bell2", 1500}, {"gain2", 4}, {"q2", 1.1f} });
    }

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

    std::unique_ptr<Component> createOverlay(Component&) override {
        return std::make_unique<EqualizerEditor>(*this);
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
                if (hz < 20000 && tick != 2 && tick != 5) {
                    const float x = a.getX() + a.getWidth() * std::log10(hz / 20.f) / 3;
                    g.setColour(Plot::gridColour(false));
                    g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
                }
            }
        }
        for (int hz : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 }) {
            const float x = a.getX() + a.getWidth() * std::log10(hz / 20.f) / 3;
            g.setColour(Plot::gridColour(true));
            g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
            plot.tick(hz < 1000 ? String(hz) : String(hz / 1000) + "k", x);
        }
        for (int db = -18; db <= 18; db += 3) {
            const float y = a.getCentreY() - db * a.getHeight() / 36;
            if (db % 6 == 0) {
                plot.label(String(db), 18, y);
            }
            g.setColour(db == 0 ? Colour(0xff414d5b) : Plot::gridColour(db % 6 == 0));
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
    }

    CycleDsp::EqualizerCore filter { 2 };
    Band previous[5] {};
    std::atomic<double> sampleRate { 48000 };
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Equalizer(); }
