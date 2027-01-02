#pragma once

#include <JuceHeader.h>

#include "Midi/VectorKey.h"

using namespace juce;

class AmaranthMidiKeyboard : public MidiKeyboardComponent {
public:
    AmaranthMidiKeyboard(MidiKeyboardState& state, Orientation orientation,
            Amaranth::VectorKeyPalette palette = Amaranth::VectorKeyPalette::SmokedSilver);

    static String getText(int note);
    void setPalette(Amaranth::VectorKeyPalette);
    void setHighlightedNote(int note);
    [[nodiscard]] int getHighlightedNote() const { return highlightedNote; }
    void setMidiRange(const Range<int>& range);

protected:
    juce::Range<float> getKeyPosition(int note, float keyWidth) const override;
    void drawBlackNote(int note, Graphics&, Rectangle<float>, bool down, bool over, Colour) override;
    void drawWhiteNote(int note, Graphics&, Rectangle<float>, bool down, bool over, Colour, Colour) override;
    void drawUpDownButton(Graphics&, int w, int h, bool over, bool down, bool up) override;

private:
    void drawKey(int note, Graphics&, Rectangle<float>, bool down, bool over) const;

    Amaranth::VectorKeyPainter painter;
    Amaranth::VectorKeyPalette palette;
    Range<int> midiRange;
    int highlightedNote = -1;

    JUCE_LEAK_DETECTOR(AmaranthMidiKeyboard)
};
