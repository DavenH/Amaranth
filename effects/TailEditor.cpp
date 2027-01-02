#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertySegmentedSelector.h>
#include <UI/Properties/PropertyControls.h>

#include "EditorFonts.h"
#include "ActionIcon.h"
#include "GainEditor.h"
#include "TailEditor.h"
#include <ReverbAssets.h>

namespace Effects {

namespace Chrome = Amaranth::CanvasChromePalette;
using Amaranth::Properties::PropertySegmentedSelector;

void drawImpulse(Graphics& g, TailState& tail, Rectangle<float> a, float duration, double rate, bool compact) {
    Plot graph { g, a, a };
    graph.grid(64, compact ? 12 : 36, 8, 6);
    Image image;
    {
        const ScopedLock guard(tail.lock);
        image = tail.spectrum ? tail.preview.spectrum : tail.preview.density;
    }
    if (image.isValid()) {
        g.setOpacity(1.f);
        g.drawImage(image, a, RectanglePlacement::stretchToFit);
    }
    for (int i = 0; i <= 8; ++i) {
        graph.tick(String(duration * i / 8, 2) + " s", a.getX() + a.getWidth() * i / 8);
    }
    if (tail.spectrum) {
        const double upper = jmin(20000., rate / 2.);
        for (int hz : { 31, 100, 300, 1000, 3000, 10000, 20000 }) {
            if (hz <= upper && (!compact || hz == 31 || hz == 300 || hz == 3000 || hz == 20000)) {
                const float portion = (float) (std::log(hz / 31.) / std::log(upper / 31.));
                graph.label(hz >= 1000 ? String(hz / 1000) + "k" : String(hz),
                        a.getRight() + 20, a.getBottom() - portion * a.getHeight());
            }
        }
    }
}

namespace {

class TailEditor final : public GainEditor {
public:
    TailEditor(Processor& processor, TailState& model, Component& editor) :
            GainEditor(processor)
        ,   tail(model)
        ,   mesh(createTailMeshEditor(effect, tail, editor)) {
        addChildComponent(*mesh);
        Fonts::styleSelector(tool);
        editor.addAndMakeVisible(tool);
        tool.onChange = [this](const String& value) {
            const bool editing = value == "mesh";
            mesh->setVisible(editing);
            mode.setVisible(!editing);
            if (editing) {
                view.setSelectedValue("spectrum", sendNotificationSync);
            }
            repaint();
        };
        editor.addAndMakeVisible(view);
        Fonts::styleSelector(mode);
        editor.addAndMakeVisible(mode);
        editor.addAndMakeVisible(play);
        play.setComponentID("ping");
        play.onClick = [this] { tail.audition = true; };
        setComponentID("tail");
        setWantsKeyboardFocus(true);
        view.setSelectedValue(tail.spectrum ? "spectrum" : "density");
        view.onChange = [this](const String& value) {
            tail.spectrum = value == "spectrum";
            repaint();
        };
        mode.onChange = [this](const String&) {
            auto next = shape();
            next.mode = (TailEnvelope::Mode) mode.selectedIndex();
            commit(next);
        };
        tail.visible = true;
    }

    ~TailEditor() override {
        endDrag();
        tail.visible = false;
    }

    void resized() override {
        view.setBounds(94, 10, 64, 24);
        tool.setBounds(166, 10, 84, 24);
        mode.setBounds(258, 10, 141, 24);
        play.setBounds(getRight() - 430, 8, 30, 28);
        mesh->setBounds(getLocalBounds());
    }

    void paint(Graphics& g) override {
        if (mesh->isVisible()) {
            return;
        }
        const auto current = shape();
        const auto axes = scale(current);
        const String modes[] { "log", "linear", "natural" };
        if (mode.selectedIndex() != (int) current.mode) {
            mode.setSelectedValue(modes[(int) current.mode]);
        }
        drawImpulse(g, tail, axes.area, duration(), effect.getSampleRate(), false);
        drawGain(g, current, axes);
    }

private:
    RangedAudioParameter* anchor(const TailPoint& p) const override {
        constexpr const char* ids[] { "early", "body", "tail" };
        return p.anchor < 0 ? nullptr : effect.state.getParameter(ids[p.anchor]);
    }

    TailEnvelope shape() const override {
        auto result = tail.snapshot();
        for (auto& p : result.points) {
            if (auto* param = anchor(p)) {
                p.db = param->convertFrom0to1(param->getValue());
            }
        }
        return result;
    }

    float duration() const { return effect.state.getRawParameterValue("length")->load(); }

    void replace(TailEnvelope next) override { tail.replace(std::move(next)); }
    Rectangle<float> plotArea() const override { return Plot::axes(getLocalBounds().toFloat(), 42); }
    String gainTitle() const override { return "Tail gain (dB)"; }
    String timeLabel(double time) const override { return String(time * duration(), 3) + " s"; }


    TailState& tail;
    std::unique_ptr<Component> mesh;
    ActionIcon play { "Play ping", ReverbAssets::ping_svg };
    PropertySegmentedSelector tool {{
        { "Gain", "gain", "gain", "Edit tail amplitude" },
        { "Mesh", "mesh", "mesh", "Edit the spectrum over time" }
    }};
    PropertySegmentedSelector view {{
        { "Density", "density", "density", "Stereo waveform density", {}, ReverbAssets::referenceCyclogram_svg },
        { "Spectrogram", "spectrum", "spectrum", "Spectrogram, 31 Hz to 20 kHz", {}, ReverbAssets::referenceSpectrogram_svg }
    }};
    PropertySegmentedSelector mode {{
        { "Log", "log", "log", "Interpolate in decibels" },
        { "Linear", "linear", "linear", "Interpolate in linear amplitude" },
        { "Natural", "natural", "natural", "Original Cycle decay with linear amplitude trim" }
    }};
};

}

std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state, Component& editor) {
    return std::make_unique<TailEditor>(effect, state, editor);
}

}
