#pragma once

#include <atomic>
#include <bitset>
#include <memory>

#include <App/SingletonAccessor.h>

#include "CycleKeyboardInput.h"
#include "JuceHeader.h"

class SingletonRepo;

class MidiKeyboard :
        public juce::Component
    ,   public SingletonAccessor
    ,   private juce::MidiKeyboardState::Listener
    ,   private juce::Timer {
public:
    using Orientation = juce::KeyboardComponentBase::Orientation;
    using NoteAndVelocity = CycleKeyboardInput::Hit;

    MidiKeyboard(SingletonRepo* repo, juce::MidiKeyboardState& state, Orientation orientation);
    ~MidiKeyboard() override;

    static juce::String getText(int note);
    [[nodiscard]] int getAuditionKey() const { return input.auditionKey(); }
    [[nodiscard]] int noteAt(juce::Point<float> position);
    [[nodiscard]] bool isNoteOn(int noteNumber) const;
    [[nodiscard]] int getLowestVisibleKey() const { return int(input.lowestVisibleKey()); }
    [[nodiscard]] NoteAndVelocity getNoteAndVelocityAtPosition(juce::Point<float> position) const;
    [[nodiscard]] juce::Rectangle<float> getRectangleForKey(int note) const;
    void setAuditionKey(int key);
    void setLowestVisibleKey(int note);

    void paint(juce::Graphics&) override;
    void resized() override;
    void colourChanged() override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusLost(FocusChangeType) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    class ScrollButton;

    void apply(const CycleKeyboardInput::Change&);
    void forward(CycleKeyboardInput::Phase, const juce::MouseEvent&);
    void repaintNote(int note);
    void drawBackground(juce::Graphics&);
    void drawKey(juce::Graphics&, int note, bool black);
    void timerCallback() override;
    void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override;
    void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override;

    std::atomic<bool> stateDirty { true };
    std::bitset<128> drawnDown;
    juce::MidiKeyboardState& keyboardState;
    CycleKeyboardInput input;
    juce::Image keys;
    std::unique_ptr<ScrollButton> scrollDown;
    std::unique_ptr<ScrollButton> scrollUp;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiKeyboard)
};
