#include "Midi/PresetMidiEditor.h"
#include "Midi/NoteTools.h"

namespace Amaranth {

void PresetMidiEditor::setAutomationLimit(double seconds) {
    if (automationLimit != seconds) {
        automationLimit = seconds;
        if (automationOnly) {
            restoreView(viewState());
        }
    }
}

void PresetMidiEditor::setControlRegions(std::vector<PresetMidiControl> points,
        std::vector<ControlRegion> regions, int singleController) {
    int selection = -1;
    if (juce::isPositiveAndBelow(selectedControl, (int) sequence.controls.size())) {
        const auto& old = sequence.controls[(size_t) selectedControl];
        for (size_t i = 0; i < points.size(); ++i) {
            if (points[i].controller == old.controller && points[i].value == old.value
                    && std::abs(points[i].timeSeconds - old.timeSeconds) < 1.e-8) {
                selection = (int) i;
                break;
            }
        }
    }
    const bool sameLayout = automationOnly == (singleController >= 0) && updateControlLayer(points, regions);
    invalidateHandle(hoveredControl);
    invalidateHandle(activeControl);
    invalidateHandle(selectedControl);
    clearControlGesture();
    selectedControl = selection;
    hoveredControl = activeControl = -1;
    if (singleController >= 0 && !automationOnly) {
        viewSteps = juce::jmin(256., sequence.durationSeconds / gridStep());
    }
    automationOnly = singleController >= 0;
    sequence.controls = std::move(points);
    controlRegions = std::move(regions);
    if (sameLayout) {
        invalidateHandle(selectedControl);
        repaint();
        return;
    }
    std::vector<int> lanes;
    for (const auto& region : controlRegions) {
        lanes.push_back(region.controller);
    }
    configureControllers(std::move(lanes));
    resized();
    repaint();
}

void PresetMidiEditor::publishControl(int index, bool removed) {
    if (removed) {
        invalidateHandle(selectedControl);
        invalidateHandle(hoveredControl);
        selectedControl = hoveredControl = -1;
    }
    if (onControlEdit) {
        // The host republishes all linked regions. Keep their old indices
        // intact until setControlRegions compares the two versions.
        onControlEdit(index, removed ? nullptr : &sequence.controls[(size_t) index]);
    } else {
        if (removed) {
            sequence.controls.erase(sequence.controls.begin() + index);
        }
        publish();
    }
}

double PresetMidiEditor::limitControlTime(int index, double seconds) const {
    if (automationOnly) {
        return juce::jlimit(0., durationLimit(), seconds);
    }
    for (const auto& region : controlRegions) {
        if ((size_t) index >= region.first && (size_t) index < region.first + region.count) {
            return region.seconds.clipValue(seconds);
        }
    }
    return juce::jlimit(0., durationLimit(), seconds);
}

bool PresetMidiEditor::isNoteSelected(int index) const {
    return selectedNotes.count(index) != 0;
}

void PresetMidiEditor::selectNote(int index) {
    if (tools) {
        tools->resetGroup();
    }
    selectedNotes.clear();
    selectedNote = index;
    if (index >= 0) {
        selectedNotes.insert(index);
    }
}

void PresetMidiEditor::selectAllNotes() {
    if (tools) {
        tools->resetGroup();
    }
    releaseAudition();
    invalidateHandle(selectedControl);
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
        const auto& note = sequence.notes[index];
        if (selectionBox->intersects(NoteTools::extent(note.expression, noteBounds(note)))) {
            selectedNotes.insert((int) index);
        }
    }
    selectedNote = selectedNotes.empty() ? -1 : *selectedNotes.begin();
    repaint();
}

PresetMidiSequence PresetMidiEditor::copyNotes() const {
    PresetMidiSequence result;
    result.tempoBpm = sequence.tempoBpm;
    result.durationSeconds = 0.;
    for (int index : selectedNotes) {
        const auto& note = sequence.notes[(size_t) index];
        result.notes.push_back(note);
        result.durationSeconds = juce::jmax(result.durationSeconds, note.startSeconds + note.durationSeconds);
    }
    return result;
}

std::optional<juce::Point<double>> PresetMidiEditor::pasteTiming(
        const PresetMidiSequence& copied, double startSeconds) const {
    if (automationOnly || copied.notes.empty() || startSeconds < 0.) {
        return std::nullopt;
    }
    const double ratio = copied.tempoBpm / sequence.tempoBpm;
    double first = copied.durationSeconds;
    for (const auto& note : copied.notes) {
        first = juce::jmin(first, note.startSeconds);
    }
    if (startSeconds + (copied.durationSeconds - first) * ratio > durationLimit() + 1.e-9) {
        return std::nullopt;
    }
    return juce::Point<double>(startSeconds - first * ratio, ratio);
}

bool PresetMidiEditor::pasteNotes(const PresetMidiSequence& copied, double startSeconds) {
    const auto timing = pasteTiming(copied, startSeconds);
    if (!timing) {
        return false;
    }
    selectNote(-1);
    invalidateHandle(selectedControl);
    selectedControl = -1;
    velocitySelected = false;
    for (auto note : copied.notes) {
        note.eventId = fixedClip ? juce::Uuid().toString() : juce::String();
        note.startSeconds = timing->x + note.startSeconds * timing->y;
        note.durationSeconds *= timing->y;
        selectedNotes.insert((int) sequence.notes.size());
        sequence.notes.push_back(note);
    }
    selectedNote = *selectedNotes.begin();
    revealPlaybackCursor(startSeconds);
    publish();
    return true;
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
        invalidateHandle(selectedControl);
        selectedControl = -1;
        repaint();
        return true;
    }
    if (key == KeyPress::backspaceKey) {
        if (selectedControl >= 0 || !selectedNotes.empty()) {
            return keyPressed(KeyPress(KeyPress::deleteKey));
        }
        return true;
    }
    if (command && code == 'D') {
        if (selectedNotes.empty()) {
            return true;
        }
        const auto selection = copyNotes();
        pasteNotes(selection, selection.durationSeconds);
        return true;
    }
    const bool octave = vertical && mods.isCommandDown();
    const bool transpose = octave || (vertical && !command && mods.isShiftDown());
    if ((command && !transpose) || (!horizontal && !vertical)) {
        return false;
    }
    const double step = sign * gridStep() * (mods.isShiftDown() ? 4 : 1);
    if (!transpose && isPositiveAndBelow(selectedControl, (int) sequence.controls.size())) {
        auto& point = sequence.controls[(size_t) selectedControl];
        const double previousTime = point.timeSeconds;
        if (horizontal) {
            point.timeSeconds = limitControlTime(selectedControl, point.timeSeconds + step);
        } else {
            point.value = jlimit(0, 127, point.value + sign);
        }
        invalidateMove(selectedControl, previousTime);
        publishControl(selectedControl, false);
        return true;
    }
    const int semitones = vertical ? sign * (octave ? 12 : 1) : 0;
    if (transpose && selectedNotes.empty()) {
        return moveSelectedNotes(semitones, 0.);
    }
    if (!selectedNotes.empty()) {
        if (vertical && velocitySelected && !transpose) {
            return false;
        }
        moveSelectedNotes(semitones, horizontal ? step : 0.);
        const auto& note = sequence.notes[(size_t) *selectedNotes.begin()];
        const int first = jlimit(note.pitch - visiblePitches + 1, note.pitch, lowestPitch());
        if (first != lowestPitch()) {
            pitchCentre = first + visiblePitches / 2;
        }
        revealPlaybackCursor(note.startSeconds);
        viewChanged();
        return true;
    }
    if (vertical) {
        const int first = lowestPitch() + sign;
        pitchCentre = jlimit(0, 128 - visiblePitches, first) + visiblePitches / 2;
        viewChanged();
        return true;
    }
    return false;
}

bool PresetMidiEditor::moveSelectedNotes(int semitones, double seconds) {
    const bool entireClip = fixedClip && selectedNotes.empty() && semitones != 0;
    if (sequence.notes.empty() || (selectedNotes.empty() && !entireClip)) {
        return true;
    }
    const auto canMove = [&](const PresetMidiNote& note) {
        return juce::isPositiveAndBelow(note.pitch + semitones, 128)
                && note.startSeconds + seconds >= 0.
                && note.startSeconds + note.durationSeconds + seconds <= durationLimit() + 1.e-9;
    };
    if (entireClip) {
        if (!std::all_of(sequence.notes.begin(), sequence.notes.end(), canMove)) {
            return true;
        }
        releaseAudition();
        for (auto& note : sequence.notes) {
            note.pitch += semitones;
        }
        pitchCentre = juce::jlimit(0, 128 - visiblePitches, lowestPitch() + semitones) + visiblePitches / 2;
    } else {
        for (const int index : selectedNotes) {
            if (!canMove(sequence.notes[(size_t) index])) {
                return true;
            }
        }
        releaseAudition();
        for (const int index : selectedNotes) {
            auto& note = sequence.notes[(size_t) index];
            note.pitch += semitones;
            note.startSeconds += seconds;
            extendDurationTo(note.startSeconds + note.durationSeconds);
        }
    }
    publish();
    return true;
}

void PresetMidiEditor::dragSelectedNotes(juce::Point<float> position) {
    int semitones = pitchAt(position.y) - pitchAt(gestureStart.y);
    double seconds = noteTimeAt(position.x) - noteTimeAt(gestureStart.x);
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
