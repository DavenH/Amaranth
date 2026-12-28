#include "AmaranthMidiKeyboard.h"

#include <Binary/Images.h>
#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "../../App/AppConstants.h"

AmaranthMidiKeyboard::AmaranthMidiKeyboard(MidiKeyboardState& state, Orientation orientation) :
        MidiKeyboardComponent(state, orientation) {
    keys = PNGImageFormat::loadFrom(Images::keys2_png, Images::keys2_pngSize);
    jassert(! keys.isNull());
}

void AmaranthMidiKeyboard::drawBlackNote(int midiNoteNumber, Graphics& g, Rectangle<float> area,
                                         bool isDown, bool isOver, Colour noteFillColour) {
    if (useVectorKeys) {
        drawVectorKey(g, area, true, isDown, isOver, midiNoteNumber == highlightedNote);
        return;
    }

    const Range<int> fullRange(Constants::LowestMidiNote, Constants::HighestMidiNote);
    MidiKeyboardPresentation::drawKey(g, keys, area, true, isDown, isOver,
            midiNoteNumber == highlightedNote, midiRange.contains(midiNoteNumber) && midiRange != fullRange);
}

void AmaranthMidiKeyboard::drawWhiteNote(int midiNoteNumber, Graphics& g, Rectangle<float> area,
                                         bool isDown, bool isOver, Colour lineColourDefault,
                                         Colour textColour) {
    if (useVectorKeys) {
        drawVectorKey(g, area, false, isDown, isOver, midiNoteNumber == highlightedNote);
        return;
    }

    const Range<int> fullRange(Constants::LowestMidiNote, Constants::HighestMidiNote);
    MidiKeyboardPresentation::drawKey(g, keys, area, false, isDown, isOver,
            midiNoteNumber == highlightedNote, midiRange.contains(midiNoteNumber) && midiRange != fullRange);
}

void AmaranthMidiKeyboard::drawUpDownButton(Graphics& g, int w, int h,
                                            const bool isMouseOver,
                                            const bool isButtonPressed,
                                            const bool movesOctavesUp) {
    MidiKeyboardPresentation::drawScrollButton(g, w, h, isMouseOver, isButtonPressed, movesOctavesUp);
}

String AmaranthMidiKeyboard::getText(int note) {
    return MidiKeyboardPresentation::noteName(note);
}

Range<float> AmaranthMidiKeyboard::getKeyPosition(int midiNoteNumber, float keyWidth) const {
    return MidiKeyboardPresentation::keyPosition(midiNoteNumber, keyWidth, useVectorKeys);
}

void AmaranthMidiKeyboard::setHighlightedNote(int note) {
    const int previousNote = highlightedNote;
    highlightedNote = note;

    repaintNote(highlightedNote);

    if (previousNote != highlightedNote) {
        repaintNote(previousNote);
    }
}

void AmaranthMidiKeyboard::setMidiRange(const Range<int>& range) {
    midiRange = range;
    repaint();
}

void AmaranthMidiKeyboard::setUseVectorKeys(bool shouldUseVectorKeys) {
    if (useVectorKeys != shouldUseVectorKeys) {
        useVectorKeys = shouldUseVectorKeys;
        resized();
        repaint();
    }
}

void AmaranthMidiKeyboard::setVectorKeyPalette(const VectorKeyPalette& palette) {
    vectorKeyPalette = palette;
    repaint();
}

void AmaranthMidiKeyboard::drawVectorKey(
        Graphics& g, Rectangle<float> area, bool blackKey,
        bool isDown, bool isOver, bool isHighlighted) const {
    Amaranth::paintVectorKey(g, area, vectorKeyPalette, blackKey, isDown, isOver || isHighlighted);
}
