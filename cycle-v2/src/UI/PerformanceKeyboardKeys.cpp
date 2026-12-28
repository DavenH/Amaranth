#include "UI/PerformanceKeyboard.h"

namespace CycleV2 {

PerformanceKeyboard::PerformanceKeyboard(
        MidiKeyboardState& state,
        MidiEventSink& sink) :
        AmaranthMidiKeyboard(state, MidiKeyboardComponent::horizontalKeyboard,
                Amaranth::VectorKeyPalette::Silver)
    ,   keyboardState(state)
    ,   eventSink(sink)
    ,   stateListener(*this) {
    setName("PerformanceKeyboard");
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    setScrollButtonsVisible(false);
    setMidiChannel(1);
    setVelocity(1.f, true);
    setAvailableRange(rangeStart, rangeStart + visibleSemitones);
    setLowestVisibleKey(rangeStart);
    keyboardState.addListener(&stateListener);
}

PerformanceKeyboard::~PerformanceKeyboard() {
    releaseAllNotes();
    keyboardState.removeListener(&stateListener);
}

Rectangle<float> PerformanceKeyboard::noteBounds(int noteNumber) const {
    if (noteNumber < rangeStart || noteNumber > rangeStart + visibleSemitones) {
        return {};
    }
    return getRectangleForKey(noteNumber).getIntersection(getLocalBounds().toFloat());
}

String PerformanceKeyboard::noteLabel(int noteNumber) const {
    return noteNumber % 12 == 0
            ? AmaranthMidiKeyboard::getText(noteNumber)
            : String {};
}

void PerformanceKeyboard::shiftOctave(int octaveDelta) {
    setRangeStart(rangeStart + octaveDelta * 12);
}

void PerformanceKeyboard::revealNote(int midiNote) {
    const int selectedNote = jlimit(0, 127, midiNote);
    int nextStart = rangeStart;
    while (selectedNote < nextStart) {
        nextStart = jmax(0, nextStart - 12);
    }
    while (selectedNote > nextStart + visibleSemitones) {
        nextStart = jmin(127 - visibleSemitones, nextStart + 12);
    }
    setRangeStart(nextStart);
}

void PerformanceKeyboard::revealRange(int lowest, int highest) {
    int bestStart = rangeStart;
    int bestOverlap = -1;
    int bestOffset = 128;
    constexpr int highestStart = 127 - visibleSemitones;
    for (int candidate = 0; ; candidate = jmin(highestStart, candidate + 12)) {
        const int overlap = jmax(0,
                jmin(highest, candidate + visibleSemitones)
                        - jmax(lowest, candidate) + 1);
        const int centresDelta = lowest + highest - 2 * candidate - visibleSemitones;
        const int offset = centresDelta < 0 ? -centresDelta : centresDelta;
        if (overlap > bestOverlap || (overlap == bestOverlap && offset < bestOffset)) {
            bestStart = candidate;
            bestOverlap = overlap;
            bestOffset = offset;
        }
        if (candidate == highestStart) {
            break;
        }
    }
    setRangeStart(bestStart);
}

void PerformanceKeyboard::setRangeStart(int noteNumber) {
    const int nextStart = jlimit(0, 127 - visibleSemitones, noteNumber);
    if (nextStart == rangeStart) {
        return;
    }

    releaseAllNotes();
    rangeStart = nextStart;
    setAvailableRange(rangeStart, rangeStart + visibleSemitones);
    setLowestVisibleKey(rangeStart);
    resized();
    repaint();
}

void PerformanceKeyboard::releaseAllNotes() {
    keyboardState.allNotesOff(1);
    eventSink.releaseMidiSource(MidiEventSource::PerformanceKeyboard);
    currentHeldNote = -1;
    currentVelocity = 0.f;
}

void PerformanceKeyboard::mirrorSequenceNote(
        int noteNumber, float velocity, bool noteOn) {
    const ScopedValueSetter<bool> visualOnly(mirroringSequenceNote, true);
    if (noteOn) {
        keyboardState.noteOn(1, noteNumber, velocity);
    } else {
        keyboardState.noteOff(1, noteNumber, velocity);
    }
}

void PerformanceKeyboard::resized() {
    if (getWidth() <= 0) {
        return;
    }
    setKeyWidth((float) getWidth() / (float) whiteKeyCount);
    AmaranthMidiKeyboard::resized();
}

bool PerformanceKeyboard::mouseDownOnKey(
        int midiNoteNumber,
        const MouseEvent& event) {
    if (event.mods.isRightButtonDown() || event.mods.isPopupMenu()) {
        if (previewNoteSelected) {
            previewNoteSelected(midiNoteNumber);
        }
        return false;
    }
    if (primaryGestureStarted) {
        primaryGestureStarted();
    }
    return true;
}

void PerformanceKeyboard::StateListener::handleNoteOn(
        MidiKeyboardState*,
        int midiChannel,
        int midiNoteNumber,
        float velocity) {
    owner.handleNoteOn(midiChannel, midiNoteNumber, velocity);
}

void PerformanceKeyboard::StateListener::handleNoteOff(
        MidiKeyboardState*,
        int midiChannel,
        int midiNoteNumber,
        float velocity) {
    owner.handleNoteOff(midiChannel, midiNoteNumber, velocity);
}

void PerformanceKeyboard::handleNoteOn(
        int midiChannel,
        int midiNoteNumber,
        float velocity) {
    currentHeldNote = midiNoteNumber;
    currentVelocity = velocity;
    if (mirroringSequenceNote) {
        return;
    }
    eventSink.enqueueMidiMessage(
            MidiMessage::noteOn(midiChannel, midiNoteNumber, velocity),
            MidiEventSource::PerformanceKeyboard);
}

void PerformanceKeyboard::handleNoteOff(
        int midiChannel,
        int midiNoteNumber,
        float velocity) {
    if (!mirroringSequenceNote) {
        eventSink.enqueueMidiMessage(
                MidiMessage::noteOff(midiChannel, midiNoteNumber, velocity),
                MidiEventSource::PerformanceKeyboard);
    }
    if (currentHeldNote == midiNoteNumber) {
        currentHeldNote = -1;
        currentVelocity = 0.f;
    }
}

}
