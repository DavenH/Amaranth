#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

bool PresetMidiEditor::isNoteSelected(int index) const {
    return selectedNotes.count(index) != 0;
}

void PresetMidiEditor::selectNote(int index) {
    selectedNotes.clear();
    selectedNote = index;
    if (index >= 0) {
        selectedNotes.insert(index);
    }
}

void PresetMidiEditor::selectAllNotes() {
    releaseAudition();
    selectedNotes.clear();
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        selectedNotes.insert((int) index);
    }
    selectedNote = selectedNotes.empty() ? -1 : *selectedNotes.begin();
    selectedControl = -1;
    velocitySelected = false;
    repaint();
}

juce::Rectangle<float> PresetMidiEditor::noteBounds(const PresetMidiNote& note) const {
    const auto row = pitchRow(note.pitch);
    return { xForTime(note.startSeconds), row.getY(),
            juce::jmax(3.f, xForTime(note.startSeconds + note.durationSeconds)
                    - xForTime(note.startSeconds)), row.getHeight() };
}

void PresetMidiEditor::updateBoxSelection(juce::Point<float> position) {
    selectionBox = juce::Rectangle<float>(gestureStart, position).getIntersection(noteGrid());
    selectedNotes = selectionBeforeBox;
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        if (selectionBox->intersects(noteBounds(sequence.notes[index]))) {
            selectedNotes.insert((int) index);
        }
    }
    selectedNote = selectedNotes.empty() ? -1 : *selectedNotes.begin();
    repaint();
}

bool PresetMidiEditor::clipShortcut(const juce::KeyPress& key) {
    using namespace juce;
    const int code = key.getKeyCode();
    const auto mods = key.getModifiers();
    const bool command = mods.isCommandDown() || mods.isCtrlDown();
    const bool horizontal = code == KeyPress::leftKey || code == KeyPress::rightKey;
    const bool vertical = code == KeyPress::upKey || code == KeyPress::downKey;
    const int sign = code == KeyPress::leftKey || code == KeyPress::downKey ? -1 : 1;
    if (activeNote >= 0 || activeVelocity >= 0 || activeControl >= 0) {
        return true;
    }
    if (command && code == 'A') {
        selectAllNotes();
        return true;
    }
    if (code == '+' || code == '=' || code == '-') {
        zoom(code == '-' ? 0.5 : 2.);
        return true;
    }
    if (code == KeyPress::homeKey || code == KeyPress::endKey) {
        seekPlayback(code == KeyPress::homeKey ? 0. : sequence.durationSeconds, true);
        return true;
    }
    if (key == KeyPress::escapeKey && (selectedControl >= 0 || !selectedNotes.empty())) {
        selectNote(-1);
        selectedControl = -1;
        repaint();
        return true;
    }
    if (key == KeyPress::backspaceKey && (selectedControl >= 0 || !selectedNotes.empty())) {
        return keyPressed(KeyPress(KeyPress::deleteKey));
    }
    if (command && code == 'D') {
        if (selectedNotes.empty()) {
            return true;
        }
        double begin = durationLimit(), end = 0.;
        for (int index : selectedNotes) {
            const auto& note = sequence.notes[(size_t) index];
            begin = jmin(begin, note.startSeconds);
            end = jmax(end, note.startSeconds + note.durationSeconds);
        }
        if (end + (end - begin) <= durationLimit() + 1.e-9) {
            const auto indices = selectedNotes;
            selectNote(-1);
            for (int index : indices) {
                auto copy = sequence.notes[(size_t) index];
                copy.startSeconds += end - begin;
                selectedNotes.insert((int) sequence.notes.size());
                sequence.notes.push_back(copy);
            }
            selectedNote = *selectedNotes.begin();
            revealPlaybackCursor(end);
            publish();
        }
        return true;
    }
    if (command || (!horizontal && !vertical)) {
        return false;
    }
    const double step = sign * gridStep() * (mods.isShiftDown() ? 4 : 1);
    if (isPositiveAndBelow(selectedControl, (int) sequence.controls.size())) {
        auto& point = sequence.controls[(size_t) selectedControl];
        if (horizontal) {
            point.timeSeconds = jlimit(0., durationLimit(), point.timeSeconds + step);
        } else {
            point.value = jlimit(0, 127, point.value + sign * (mods.isShiftDown() ? 10 : 1));
        }
        publish();
        return true;
    }
    if (!selectedNotes.empty()) {
        if (vertical && velocitySelected && !mods.isShiftDown()) {
            return false;
        }
        moveSelectedNotes(vertical ? sign * (mods.isShiftDown() ? 12 : 1) : 0, horizontal ? step : 0.);
        const auto& note = sequence.notes[(size_t) *selectedNotes.begin()];
        lowestPitch = jlimit(note.pitch - visiblePitches + 1, note.pitch, lowestPitch);
        revealPlaybackCursor(note.startSeconds);
        return true;
    }
    if (vertical) {
        lowestPitch = jlimit(0, 128 - visiblePitches, lowestPitch + sign * (mods.isShiftDown() ? 12 : 1));
        repaint();
        return true;
    }
    return false;
}

bool PresetMidiEditor::moveSelectedNotes(int semitones, double seconds) {
    for (const int index : selectedNotes) {
        const auto& note = sequence.notes[(size_t) index];
        if (note.pitch + semitones < 0 || note.pitch + semitones > 127
                || note.startSeconds + seconds < 0.0
                || note.startSeconds + note.durationSeconds + seconds
                        > durationLimit()) {
            return true;
        }
    }
    if (!selectedNotes.empty()) {
        releaseAudition();
        for (const int index : selectedNotes) {
            auto& note = sequence.notes[(size_t) index];
            note.pitch += semitones;
            note.startSeconds += seconds;
            extendDurationTo(note.startSeconds + note.durationSeconds);
        }
        publish();
    }
    return true;
}

void PresetMidiEditor::dragSelectedNotes(juce::Point<float> position) {
    int semitones = pitchAt(position.y) - pitchAt(gestureStart.y);
    double seconds = timeAt(position.x) - timeAt(gestureStart.x);
    for (const auto& [index, note] : draggedNotes) {
        semitones = juce::jlimit(-note.pitch, 127 - note.pitch, semitones);
        seconds = juce::jlimit(-note.startSeconds,
                durationLimit()
                        - note.startSeconds - note.durationSeconds, seconds);
    }
    for (const auto& [index, original] : draggedNotes) {
        auto& note = sequence.notes[(size_t) index];
        note.pitch = original.pitch + semitones;
        note.startSeconds = original.startSeconds + seconds;
        extendDurationTo(note.startSeconds + note.durationSeconds);
    }
}

}
