#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/CanvasChromeMetrics.h>
#include <UI/Properties/PropertyControls.h>

#include "ChorusEngine.h"
#include "Processor.h"

namespace Effects {

namespace {

namespace Chrome = Amaranth::CanvasChromePalette;
using namespace Amaranth::Properties;

class MotionEditor final : public DialOverlay {
public:
    MotionEditor(AudioProcessorValueTreeState& state, int height) :
            plotHeight(height)
        ,   rate(*state.getParameter("rate"))
        ,   depth(*state.getParameter("depth")) {
        setMouseCursor(MouseCursor::DraggingHandCursor);
        setName("Chorus rate and depth");
    }

    bool hitTest(int, int y) override { return y < plotHeight; }
    int dialHeaderHeight() const override { return 20; }

    Placement placeDial(int slot, Rectangle<int> row) const override {
        for (int i = 0; i < (int) std::size(groups); ++i) {
            const auto& group = groups[i];
            if (slot < group.first + group.count) {
                const int left = groupBounds(i).getX() + (slot - group.first) * dialWidth;
                return { row.withX(left).withWidth(dialWidth), group.accent };
            }
        }
        jassertfalse;
        return {};
    }

    void paint(Graphics& g) override {
        const Font font(FontOptions(CanvasChromeMetrics::sectionTitleFontSize, Font::bold));
        g.setFont(font);
        for (int i = 0; i < (int) std::size(groups); ++i) {
            const auto& group = groups[i];
            const auto heading = propertyGroupLabelLayout(groupBounds(i).toFloat(),
                    font.getStringWidthFloat(group.name) + 10);
            g.setColour(group.accent.withAlpha(0.32f));
            g.fillRect(heading.leftRule);
            g.fillRect(heading.rightRule);
            g.setColour(group.accent);
            g.drawText(group.name, heading.text, Justification::centred);
        }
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
    struct Group {
        String name;
        int first, count;
        Colour accent;
    };

    Rectangle<int> groupBounds(int index) const {
        const auto& group = groups[index];
        const int gapSpace = getWidth() - 9 * dialWidth;
        const int left = group.first * dialWidth + index * gapSpace / ((int) std::size(groups) - 1);
        return { left, getHeight() - dialHeight - dialHeaderHeight(), group.count * dialWidth, dialHeaderHeight() };
    }

    static constexpr int dialWidth = 76;
    const Group groups[4] {
        { "Motion", 0, 3, Colour(0xffffab74) },
        { "Chorus send", 3, 2, Colour(0xff8ecac2) },
        { "Feedback", 5, 2, Chrome::focus },
        { "Mix", 7, 2, Chrome::navigationAccent }
    };
    const int plotHeight;
    RangedAudioParameter& rate;
    RangedAudioParameter& depth;
    Point<float> start;
};

}

class Chorus final : public Processor {
public:
    Chorus() : Processor(9, {
        { "rate", "Rate", " Hz", 0.05f, 1.6f, 0.37f, 0.01f, 0.65f, false, {}, {},
                "How fast the chorus voices move." },
        { "depth", "Depth", " ms", 0, 4, 1.6f, 0.01f, 1, false, {}, {},
                "How far each voice moves from its original delay time." },
        { "detune", "Detune", " ct", 0, 8, 0, 0.1f, 1, false, {}, {},
                "Spreads each voice pair above and below the original pitch. Each extra pair adds this many cents." },
        { "cutoff", "Low cut", " Hz", 30, 1200, 180, 1, 0.5f, false, {}, {},
                "Keeps bass below this frequency out of the chorus. The dry sound stays full." },
        { "protect", "Ducking", "%", 0, 100, 75, 1, 1, false, {}, {},
                "Turn up to keep the start of each note clear. Less of each attack goes into the chorus." },
        { "body", "Center level", "%", 0, 100, 30, 1, 1, false, {}, {},
                "Adds chorus to the stereo center. At zero, the chorus disappears in mono." },
        { "level", "Wet level", "%", 0, 100, 32, 1, 1, false, {}, {},
                "Adds the chorus voices to the unchanged dry sound." },
        { "feedback", "Feedback", "%", 0, 75, 0, 1, 1, false, {}, "Amount",
                "Feeds the voices back into the opposite channel for a denser sound." },
        { "damping", "Damping", " Hz", 1000, 16000, 6000, 1, 0.5f, false, {}, {},
                "Lower this frequency to darken each repeat. Only affects the sound when Feedback is above zero." },
        { "voices", "Voices per side", "", 0, 3, 1, 1, 1, true, { "2", "4", "6", "8" } }
    }) {
        program("Default", {});
        program("Subtle Double", { {"voices", 0}, {"rate", 0.23f}, {"depth", 1.1f}, {"level", 23}, {"body", 48} });
        program("Pure Width", { {"body", 0}, {"level", 46}, {"depth", 2.2f} });
        program("Bass Overtones", { {"cutoff", 460}, {"depth", 1.4f}, {"level", 42}, {"body", 12} });
        program("Plucked Strings", { {"voices", 0}, {"rate", 0.55f}, {"protect", 98}, {"depth", 1.1f}, {"level", 39} });
        program("Slow Ensemble", { {"voices", 2}, {"detune", 6}, {"rate", 0.19f}, {"depth", 3.8f},
                {"protect", 25}, {"body", 62}, {"level", 42} });
        program("Rotating Keys", { {"rate", 1.18f}, {"depth", 1.3f}, {"level", 48}, {"body", 52} });
        program("Dense Ensemble", { {"voices", 2}, {"detune", 6}, {"rate", 0.19f}, {"depth", 3.8f},
                {"protect", 25}, {"body", 62}, {"level", 42}, {"feedback", 58} });
        program("Velvet Swell", { {"voices", 3}, {"detune", 8}, {"rate", 0.31f}, {"depth", 2.8f},
                {"protect", 80}, {"body", 65}, {"level", 57}, {"feedback", 73}, {"damping", 3400} });
        program("Neutral", { {"level", 0} });
    }

    int dialPosition(int index) const override {
        // Keep feedback and its filter together before the two level controls.
        constexpr int positions[] { 0, 1, 2, 3, 4, 7, 8, 5, 6 };
        return positions[index];
    }

    int editorWidth() const override { return 800; }
    int plotHeight() const override { return 230; }
    double getTailLengthSeconds() const override { return 1.4; }

    void prepareToPlay(double rate, int frames) override {
        engine.prepare(rate, frames);
    }

    void reset() override {
        engine.reset();
    }

    void process(AudioBuffer<float>& audio) override {
        engine.process(audio, { value(0), value(1), value(2), value(3), value(4) * 0.01f, value(5) * 0.01f,
                value(6) * 0.01f, value(7) * 0.01f, value(8), groupCount() });
    }

    std::unique_ptr<Component> createOverlay(Component&) override {
        return std::make_unique<MotionEditor>(state, plotHeight());
    }

    void draw(const Plot& plot) override {
        plot.grid(48, 35, 8, 5);
        const auto a = plot.area;
        const float rate = value(0);
        const float depth = value(1);
        const float detune = value(2);
        const auto y = [a](float ms) { return jmap(ms, 0.f, 35.f, a.getBottom(), a.getY()); };
        for (int i = 0; i <= 6; ++i) {
            plot.tick(String(i) + " s", a.getX() + a.getWidth() * i / 6);
        }
        for (int ms = 0; ms <= 35; ms += 5) {
            plot.label(String(ms) + (ms == 35 ? " ms" : ""), a.getX() - 19, y((float) ms));
        }
        const int groups = groupCount();
        const float opacity = 1.f / groups;
        for (int voice = 0; voice < groups * ChorusEngine::tapsPerGroup; ++voice) {
            Path curve;
            const int points = roundToInt(a.getWidth() / 2);
            const float baseline = y(engine.delayMs(voice, 0, 0, 0, 0));
            curve.startNewSubPath(a.getX(), y(engine.delayMs(voice, 0, depth, 0, detune)));
            for (int i = 1; i <= points; ++i) {
                const float x = (float) i / points;
                curve.lineTo(a.getX() + a.getWidth() * x, y(engine.delayMs(voice, 6 * x * rate, depth, 6 * x, detune)));
            }
            const bool left = voice % 2 == 0;
            const auto colour = left ? plot.accent(0.66f) : Colour(0xff8ecac2);
            auto& g = plot.g;
            g.setColour(colour.withAlpha(0.12f * opacity));
            g.drawHorizontalLine(roundToInt(baseline), a.getX(), a.getRight());
            Path fill = curve;
            fill.lineTo(a.getRight(), baseline);
            fill.lineTo(a.getX(), baseline);
            fill.closeSubPath();
            g.setColour(colour.withAlpha(0.19f * opacity));
            g.fillPath(fill);
            g.setColour(colour.withAlpha(0.65f + 0.35f * opacity));
            g.strokePath(curve, PathStrokeType(1.f + 0.6f * opacity));
        }
        plot.g.setFont(FontOptions(11.f, Font::bold));
        for (int channel = 0; channel < 2; ++channel) {
            plot.g.setColour(channel == 0 ? plot.accent(0.66f) : Colour(0xff8ecac2));
            plot.g.drawText(channel == 0 ? "L" : "R", roundToInt(a.getRight()) + 3,
                    roundToInt(a.getCentreY()) - 16 + channel * 18, 30, 14, Justification::centred);
        }
    }

private:
    int groupCount() const { return roundToInt(value(9)) + 1; }

    ChorusEngine engine;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Chorus(); }
