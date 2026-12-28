#include "ChorusEngine.h"
#include "Processor.h"

namespace Effects {

namespace {

class MotionEditor final : public Component {
public:
    explicit MotionEditor(AudioProcessorValueTreeState& state) :
            rate(*state.getParameter("rate"))
        ,   depth(*state.getParameter("depth")) {
        setMouseCursor(MouseCursor::DraggingHandCursor);
        setName("Chorus rate and drift");
    }

    void mouseDown(const MouseEvent&) override {
        start = { rate.getValue(), depth.getValue() };
        rate.beginChangeGesture();
        depth.beginChangeGesture();
    }

    void mouseDrag(const MouseEvent& e) override {
        const float scale = e.mods.isShiftDown() ? 0.1f : 1.f;
        rate.setValueNotifyingHost(jlimit(0.f, 1.f, start.x + e.getDistanceFromDragStartX() * scale / 300));
        depth.setValueNotifyingHost(jlimit(0.f, 1.f, start.y - e.getDistanceFromDragStartY() * scale / 150));
    }

    void mouseUp(const MouseEvent&) override {
        rate.endChangeGesture();
        depth.endChangeGesture();
    }

private:
    RangedAudioParameter& rate;
    RangedAudioParameter& depth;
    Point<float> start;
};

}

class Chorus final : public Processor {
public:
    Chorus() : Processor(4, {
        { "rate", "Rate", " Hz", 0.05f, 1.6f, 0.37f, 0.01f, 0.65f },
        { "depth", "Drift", " ms", 0, 4, 1.6f, 0.01f },
        { "level", "Wet level", "%", 0, 100, 32, 1 },
        { "cutoff", "Low cut", " Hz", 30, 1200, 180, 1, 0.5f },
        { "protect", "Attack protect", "%", 0, 100, 75, 1 },
        { "body", "Mono body", "%", 0, 100, 30, 1 },
        { "feedback", "Feedback", "%", 0, 75, 0, 1 },
        { "damping", "Loop high cut", " Hz", 1000, 16000, 6000, 1, 0.5f }
    }) {
        program("Default", {});
        program("Subtle Double", { {"rate", 0.23f}, {"depth", 1.1f}, {"level", 23}, {"body", 48} });
        program("Pure Width", { {"body", 0}, {"level", 46}, {"depth", 2.2f} });
        program("Bass Overtones", { {"cutoff", 460}, {"depth", 1.4f}, {"level", 42}, {"body", 12} });
        program("Plucked Strings", { {"rate", 0.55f}, {"protect", 98}, {"depth", 1.1f}, {"level", 39} });
        program("Slow Ensemble", { {"rate", 0.19f}, {"depth", 3.8f}, {"protect", 25}, {"body", 62}, {"level", 42} });
        program("Rotating Keys", { {"rate", 1.18f}, {"depth", 1.3f}, {"level", 48}, {"body", 52} });
        program("Dense Ensemble", { {"rate", 0.19f}, {"depth", 3.8f}, {"protect", 25}, {"body", 62},
                {"level", 42}, {"feedback", 58} });
        program("Velvet Swell", { {"rate", 0.31f}, {"depth", 2.8f}, {"protect", 80}, {"body", 65},
                {"level", 57}, {"feedback", 73}, {"damping", 3400} });
        program("Neutral", { {"level", 0} });
    }

    int editorWidth() const override { return 800; }
    int plotHeight() const override { return 230; }
    double getTailLengthSeconds() const override { return 1.3; }

    void prepareToPlay(double rate, int frames) override {
        engine.prepare(rate, frames);
    }

    void reset() override {
        engine.reset();
    }

    void process(AudioBuffer<float>& audio) override {
        engine.process(audio, { value(0), value(1), value(2) * 0.01f, value(3),
                value(4) * 0.01f, value(5) * 0.01f, value(6) * 0.01f, value(7) });
    }

    std::unique_ptr<Component> createOverlay(Component&) override {
        return std::make_unique<MotionEditor>(state);
    }

    void draw(const Plot& plot) override {
        plot.grid(48, 25, 8, 5);
        const auto a = plot.area;
        const float rate = value(0);
        const float depth = value(1);
        const auto y = [a](float ms) { return jmap(ms, 5.f, 30.f, a.getBottom(), a.getY()); };
        for (int i = 0; i <= 6; ++i) {
            plot.tick(String(i) + " s", a.getX() + a.getWidth() * i / 6);
        }
        for (int ms = 5; ms <= 30; ms += 5) {
            plot.label(String(ms) + (ms == 30 ? " ms" : ""), a.getX() - 19, y((float) ms));
        }
        for (int voice = 0; voice < 4; ++voice) {
            Path curve;
            const int points = roundToInt(a.getWidth() / 2);
            const float baseline = y(engine.delayMs(voice, 0, 0));
            curve.startNewSubPath(a.getX(), y(engine.delayMs(voice, 0, depth)));
            for (int i = 1; i <= points; ++i) {
                const float x = (float) i / points;
                curve.lineTo(a.getX() + a.getWidth() * x, y(engine.delayMs(voice, 6 * x * rate, depth)));
            }
            const bool left = voice % 2 == 0;
            const auto colour = left ? plot.accent(0.66f) : Colour(0xff8ecac2);
            auto& g = plot.g;
            g.setColour(colour.withAlpha(0.12f));
            g.drawHorizontalLine(roundToInt(baseline), a.getX(), a.getRight());
            Path fill = curve;
            fill.lineTo(a.getRight(), baseline);
            fill.lineTo(a.getX(), baseline);
            fill.closeSubPath();
            g.setColour(colour.withAlpha(0.19f));
            g.fillPath(fill);
            g.setColour(colour);
            g.strokePath(curve, PathStrokeType(1.6f));
            g.setFont(FontOptions(11.f));
            g.drawText(String(left ? "L" : "R") + String(voice / 2 + 1),
                    roundToInt(a.getRight()) + 3, roundToInt(baseline) - 7,
                    30, 14, Justification::centred);
        }
    }

private:
    ChorusEngine engine;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Chorus(); }
