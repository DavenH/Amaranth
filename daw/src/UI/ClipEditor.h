#pragma once

#include "Commands/Session.h"
#include "UI/AudioPreview.h"
#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {

class ClipEditor final :
        public juce::Component
    ,   private juce::Timer {
public:
    ClipEditor(Session& session, AudioPreview& waveforms);
    ~ClipEditor() override;
    static juce::NormalisableRange<double> gainRange();
    void bind(Tree clip, const Theme& theme, juce::Colour tint);
    void visibilityChanged() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::function<void(const juce::String&)> notice;

private:
    using Area = juce::Rectangle<int>;
    enum class Part { None, Start, End, Window };

    struct Gain final : juce::Slider {
        explicit Gain(ClipEditor& parent) : editor(parent) {}
        void paint(juce::Graphics&) override;
        ClipEditor& editor;
    };

    struct Keys final : juce::KeyboardComponentBase {
        explicit Keys(ClipEditor& parent);
        juce::Range<float> getKeyPosition(int note, float keyWidth) const override;
        void drawKeyboardBackground(juce::Graphics&, juce::Rectangle<float>) override;
        void drawWhiteKey(int, juce::Graphics&, juce::Rectangle<float>) override;
        void drawBlackKey(int, juce::Graphics&, juce::Rectangle<float>) override;
        void drawKey(int, juce::Graphics&, juce::Rectangle<float>);
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
        ClipEditor& editor;
        Amaranth::VectorKeyPainter painter;
        int hover = -1;
    };

    void refresh();
    void showRange();
    void enter(juce::TextEditor&);
    void commit(const juce::var& change);
    void setRoot(int note);
    void setGain(double value);
    void setWindow(juce::Range<int> range);
    void audition();
    void stop();
    void timerCallback() override;
    int xAt(int sample) const;
    Part hit(juce::Point<int>) const;
    void paintSource(juce::Graphics&);

    Session& session;
    AudioPreview& waveforms;
    Tree clip;
    Theme palette;
    juce::Colour tint;
    IconButton listen { Icon::Play };
    juce::TextEditor start { "Start" }, end { "End" }, level { "Gain" };
    Gain knob { *this };
    Keys keys { *this };
    Area wave, duration, pitch, gainTitle;
    int samples = 0;
    double rate = 0.;
    int root = 60;
    int cursor = -1;
    Part drag = Part::None;
    int anchor = 0;
    bool fine = false;
    juce::Range<int> window, original;
};

}
