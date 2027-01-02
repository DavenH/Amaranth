#include "AmaranthMidiKeyboard.h"

#include "App/AppConstants.h"

AmaranthMidiKeyboard::AmaranthMidiKeyboard(MidiKeyboardState& state, Orientation orientation,
        Amaranth::VectorKeyPalette finish) :
        MidiKeyboardComponent(state, orientation)
    ,   palette(finish) {
    setOctaveForMiddleC(3);
    setBlackNoteWidthProportion(Amaranth::VectorKeyPainter::accidentalWidth);
    setBlackNoteLengthProportion(Amaranth::VectorKeyPainter::accidentalLength(palette));
    setColour(whiteNoteColourId, Colour(0xff090c10));
}

Range<float> AmaranthMidiKeyboard::getKeyPosition(int note, float keyWidth) const {
    return Amaranth::VectorKeyPainter::stripPosition(note, keyWidth);
}

void AmaranthMidiKeyboard::drawBlackNote(int note, Graphics& g, Rectangle<float> area,
        bool down, bool over, Colour) {
    drawKey(note, g, area, down, over);
}

void AmaranthMidiKeyboard::drawWhiteNote(int note, Graphics& g, Rectangle<float> area,
        bool down, bool over, Colour, Colour) {
    drawKey(note, g, area, down, over);
}

void AmaranthMidiKeyboard::drawKey(int note, Graphics& g, Rectangle<float> area, bool down, bool over) const {
    const Range<int> fullRange(Constants::LowestMidiNote, Constants::HighestMidiNote);
    painter.paintStripKey(g, *this, area, palette, note,
            { down, over, note == highlightedNote, midiRange.contains(note) && midiRange != fullRange },
            getOctaveForMiddleC());
}

void AmaranthMidiKeyboard::drawUpDownButton(Graphics& g, int w, int h,
                                            const bool isMouseOver,
                                            const bool isButtonPressed,
                                            const bool movesOctavesUp) {
    g.fillAll(Colour::greyLevel(0.12f));

    Path path;
    path.lineTo(0.0f, 1.0f);
    path.lineTo(1.0f, 0.5f);
    path.closeSubPath();

    if (! movesOctavesUp) {
        path.applyTransform(AffineTransform::rotation(MathConstants<float>::pi, 0.5f, 0.5f));
    }

    g.setColour(Colour::greyLevel(0.5f).withAlpha(isButtonPressed ? 1.0f : (isMouseOver ? 0.6f : 0.25f)));
    g.fillPath(path, path.getTransformToScaleToFit(3.0f, 16.0f, w - 6.0f, h - 32.0f, false));
}

String AmaranthMidiKeyboard::getText(int note) {
    return note < 12 ? String() : MidiMessage::getMidiNoteName(note, true, true, 3);
}

void AmaranthMidiKeyboard::setPalette(Amaranth::VectorKeyPalette finish) {
    palette = finish;
    setBlackNoteLengthProportion(Amaranth::VectorKeyPainter::accidentalLength(palette));
    repaint();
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
