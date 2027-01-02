#pragma once

#include "Processor.h"
#include "UI/InstrumentTheme.h"
#include "UI/Widgets/AmaranthMidiKeyboard.h"

namespace Inlay {

juce::String noteName(int note);
juce::String centText(int cents);

class KeyMap final :
        public juce::Component
    ,   private juce::MidiKeyboardState::Listener {
public:
    KeyMap(Processor&, Instrument&, const Amaranth::InstrumentTheme&);
    ~KeyMap() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void layout(juce::Rectangle<int>);
    void zoom(float factor, int anchor = -1);
    void update(int index, bool reveal);
    void showNote(int note);
    std::function<void(int)> select;
    std::function<void()> changed;
    std::function<void()> velocityMoved;
    int velocityHeight() const { return keys.getY() - 4; }
    std::function<void(bool, bool)> zoomChanged;
    juce::Viewport view;

private:
    void place(float centre, int screen);
    void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override;
    void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override;
    float edge(int note) const;
    juce::Rectangle<float> boundsFor(int index) const;
    int boundary(float x) const;
    int velocityBoundary(juce::Point<float>, bool& lower) const;

    Processor& synth;
    Instrument& instrument;
    const Amaranth::InstrumentTheme& theme;
    juce::MidiKeyboardState state;
    struct Keyboard : AmaranthMidiKeyboard {
        using AmaranthMidiKeyboard::AmaranthMidiKeyboard;

        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
            juce::Component::mouseWheelMove(e, wheel);
        }
    };
    Keyboard keys;
    int selected {};
    int dragging = -1;
    int original {};
    bool velocityDrag {};
    bool lowerEdge {};
    float magnification = 2.f;
};

}
