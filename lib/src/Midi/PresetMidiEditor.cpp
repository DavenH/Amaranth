#include <algorithm>
#include <cmath>

#include "Midi/PresetMidiEditor.h"
#include "Midi/NoteTools.h"
#include "Midi/CanvasChromePalette.h"
#include "Midi/PlaybackCursor.h"

namespace Amaranth {

using namespace juce;

PresetMidiEditor::PresetMidiEditor(
        PresetMidiSequence phrase,
        ChangeCallback callback,
        std::function<void()> togglePlayback,
        AuditionCallback auditionCallback,
        PlaybackTimeCallback playbackTimeCallback,
        std::vector<int> mappedControllers,
        SeekCallback seek, double initialPlaybackPosition, bool fixedLength) :
        fixedClip(fixedLength)
    ,   visiblePitches(36)
    ,   noteColour(CanvasChromePalette::focus)
    ,   sequence(std::move(phrase))
    ,   history(sequence)
    ,   onChange(std::move(callback))
    ,   onTogglePlayback(std::move(togglePlayback))
    ,   onAudition(std::move(auditionCallback))
    ,   playbackTime(std::move(playbackTimeCallback))
    ,   onSeek(std::move(seek))
    ,   cursorSeconds(jlimit(0.0, sequence.durationSeconds, initialPlaybackPosition)) {
    if (fixedClip) {
        tools = std::make_unique<NoteTools>(*this);
        tools->updateChords();
    }
    setName("PresetMidiEditor");
    setSize(1120, 820);
    setWantsKeyboardFocus(true);
    if (!fixedClip) {
        addAndMakeVisible(clearButton);
        addAndMakeVisible(snapButton);
    }
    snapButton.setName("PresetMidiEditor.Snap");
    snapButton.setToggleState(true, dontSendNotification);
    snapButton.setClickingTogglesState(true);
    snapButton.setWantsKeyboardFocus(false);
    snapButton.setMouseClickGrabsKeyboardFocus(false);
    snapButton.setTooltip("Snap note and controller timing to the grid");
    snapButton.onClick = [this] {
        if (isShowing()) {
            grabKeyboardFocus();
        }
        repaint();
    };
    addChildComponent(tempoValue);
    tempoValue.setVisible(!fixedClip);
    tempoValue.setName("PresetMidiEditor.Tempo");
    tempoValue.setEditable(true, true, false);
    tempoValue.setFont(FontOptions(13.f));
    tempoValue.setJustificationType(Justification::centred);
    tempoValue.setColour(Label::textColourId, CanvasChromePalette::text);
    tempoValue.setColour(Label::backgroundColourId, CanvasChromePalette::restingControlSurface);
    tempoValue.setColour(Label::outlineColourId, CanvasChromePalette::border);
    tempoValue.setColour(TextEditor::textColourId, CanvasChromePalette::text);
    tempoValue.setColour(TextEditor::backgroundColourId, CanvasChromePalette::restingControlSurface);
    tempoValue.setColour(TextEditor::focusedOutlineColourId, CanvasChromePalette::focus);
    tempoValue.setColour(TextEditor::highlightColourId, CanvasChromePalette::border);
    tempoValue.setText(String(sequence.tempoBpm, 1) + " BPM", dontSendNotification);
    tempoValue.setTooltip("Sets the grid and delay tempo. Note and automation times stay unchanged.");
    tempoValue.onEditorShow = [this] {
        if (auto* editor = tempoValue.getCurrentTextEditor()) {
            editor->setText(String(sequence.tempoBpm, 1));
            editor->setInputRestrictions(5, "0123456789.");
            editor->selectAll();
        }
    };
    tempoValue.onTextChange = [this] {
        const double entered = tempoValue.getText().getDoubleValue();
        const double bpm = entered > 0.0 ? jlimit(PresetMidiSequence::minimumTempoBpm,
                PresetMidiSequence::maximumTempoBpm, std::round(entered * 10.0) / 10.0)
                : sequence.tempoBpm;
        tempoValue.setText(String(bpm, 1) + " BPM", dontSendNotification);
        if (bpm != sequence.tempoBpm) {
            sequence.tempoBpm = bpm;
            timeOffsetSteps = jmin(timeOffsetSteps, (double) maximumTimeOffsetSteps());
            publish();
        }
        if (isShowing()) {
            grabKeyboardFocus();
        }
    };
    addAndMakeVisible(automationScroll);
    automationScroll.setName("PresetMidiEditor.Controllers");
    automationScroll.setAutoHide(true);
    automationScroll.setSingleStepSize(controllerStride);
    automationScroll.setColour(ScrollBar::thumbColourId, CanvasChromePalette::border);
    automationScroll.addListener(this);
    configureControllers(std::move(mappedControllers));
    updateDurationRange();
    clearButton.onClick = [this] { clearEvents(); };
    if (fixedClip) {
        pitchCentre = 60;
    }
    notePitches = MidiPatternMiniMap::pitchRange(sequence, 1, 0);
    if (!sequence.notes.empty()) {
        pitchCentre = (notePitches.getStart() + notePitches.getEnd()) / 2;
    }
    revealPlaybackCursor(cursorSeconds);
    if (playbackTime) {
        startTimerHz(30);
    }
}

PresetMidiEditor::~PresetMidiEditor() {
    automationScroll.removeListener(this);
    releaseAudition();
}

void PresetMidiEditor::clearEvents() {
    controlLayer = {};
    releaseAudition();
    clearControlGesture();
    sequence.notes.clear();
    if (!onControlEdit || automationOnly) {
        sequence.controls.clear();
    }
    selectNote(-1);
    selectedControl = hoveredControl = activeControl = activeNote = activeVelocity = -1;
    lastEditedNote.reset();
    publish();
}

void PresetMidiEditor::setSnapEnabled(bool enabled) {
    snapButton.setToggleState(enabled, dontSendNotification);
}

void PresetMidiEditor::setPalette(const MidiEditorPalette& colours) {
    palette = colours;
    controlScale = 0.f;
    automationScroll.setColour(ScrollBar::thumbColourId, palette.mutedText);
    repaint();
}

void PresetMidiEditor::setNoteColour(Colour colour) {
    noteColour = colour;
    repaint();
}

void PresetMidiEditor::setSaveRequest(std::function<void()> callback) {
    onSaveRequest = std::move(callback);
    addAndMakeVisible(saveButton);
    saveButton.setName("PresetMidiEditor.Save");
    saveButton.onClick = [this] {
        if (onSaveRequest) {
            onSaveRequest();
        }
    };
    resized();
}

int PresetMidiEditor::lowestPitch() const {
    return jlimit(0, 128 - visiblePitches, pitchCentre - visiblePitches / 2);
}

void PresetMidiEditor::setLaneVisibility(bool velocity, bool controllersVisible) {
    if (showVelocity == velocity && showControllers == controllersVisible) {
        return;
    }
    showVelocity = velocity;
    showControllers = controllersVisible;
    if (!showVelocity) {
        velocitySelected = false;
        activeVelocity = -1;
    }
    if (!showControllers && !automationOnly) {
        clearControlGesture();
        activeControl = selectedControl = hoveredControl = -1;
    }
    resized();
    viewChanged();
}

void PresetMidiEditor::resized() {
    controlLayer = {};
    saveButton.setBounds(getWidth() - 158, 8, 70, 28);
    tempoValue.setBounds(16, 8, 108, 28);
    snapButton.setBounds(148, 8, 116, 28);
    clearButton.setBounds(getWidth() - 80, 8, 64, 28);
    updatePitchRange();
    const auto area = automationBounds();
    if (area.isEmpty()) {
        automationScroll.setVisible(false);
        return;
    }
    const double totalHeight = (double) controllerStride * (double) controllers.size() - laneGap;
    automationScroll.setBounds(getWidth() - 12, roundToInt(area.getY()),
            8, roundToInt(area.getHeight()));
    automationScroll.setRangeLimits(0.0, jmax(totalHeight, (double) area.getHeight()),
            dontSendNotification);
    automationScroll.setCurrentRange(automationScroll.getCurrentRangeStart(),
            area.getHeight(), dontSendNotification);
    automationScroll.setVisible(totalHeight > area.getHeight() && !(tools && tools->expressionMode()));
}

void PresetMidiEditor::scrollBarMoved(ScrollBar*, double) {
    controlLayer = {};
    repaint();
}

void PresetMidiEditor::configureControllers(std::vector<int> mappedControllers) {
    controllers = std::move(mappedControllers);
    for (const auto& point : sequence.controls) {
        controllers.push_back(point.controller);
    }
    if (controllers.empty()) {
        controllers.push_back(1);
    }
    std::sort(controllers.begin(), controllers.end());
    controllers.erase(std::unique(controllers.begin(), controllers.end()),
            controllers.end());
    if (!onControlEdit) {
        setSize(1120, 820 + controllerStride * ((int) controllers.size() - 1));
    }
}

void PresetMidiEditor::timerCallback() {
    const auto position = playbackTime ? playbackTime() : std::optional<double> {};
    if (position.has_value()) {
        setPlaybackPosition(*position);
    } else if (wasPlaybackActive) {
        repaint();
    }
    wasPlaybackActive = position.has_value();
}

void PresetMidiEditor::setPlaybackPosition(double seconds) {
    const double previous = cursorSeconds;
    cursorSeconds = jlimit(0.0, timelineDuration(), seconds);
    if (!fixedClip) {
        if (!draggingPlayback) {
            revealPlaybackCursor(cursorSeconds);
        }
        repaint();
    } else if (previous != cursorSeconds) {
        if (tools && !draggingPlayback) {
            tools->hidePreview();
        }
        for (auto time : { previous, cursorSeconds }) {
            repaint(PlaybackCursor::bounds(xForTime(time) + 0.5f, getHeight()));
        }
    }
}

double PresetMidiEditor::cursorPosition() const {
    const auto position = playbackTime ? playbackTime() : std::optional<double> {};
    return jlimit(0.0, timelineDuration(), position.value_or(cursorSeconds));
}

void PresetMidiEditor::revealPlaybackCursor(double seconds) {
    if (seconds < timeOffset() || seconds >= timeOffset() + visibleDuration()) {
        controlLayer = {};
        if (fixedClip) {
            const auto limit = jmax(0., timelineDuration() - visibleDuration());
            timeOffsetSteps = jlimit(0., limit, seconds - visibleDuration() * 0.5) / gridStep();
        } else {
            timeOffsetSteps = jlimit(0, timeOffsetLimit(sequence.durationSeconds),
                    (int) (seconds / gridStep()) - 8);
        }
    }
}

void PresetMidiEditor::audition(int pitch, int velocity) {
    if (auditionPitch == pitch) {
        return;
    }
    releaseAudition();
    if (onAudition) {
        auditionPitch = pitch;
        onAudition(pitch, velocity, true);
    }
}

void PresetMidiEditor::releaseAudition() {
    if (auditionPitch >= 0 && onAudition) {
        onAudition(auditionPitch, 0, false);
    }
    auditionPitch = -1;
}

void PresetMidiEditor::updateDurationRange() {
    double lastEvent = 0.0;
    for (const auto& note : sequence.notes) {
        lastEvent = jmax(lastEvent, note.startSeconds + note.durationSeconds);
    }
    for (const auto& control : sequence.controls) {
        lastEvent = jmax(lastEvent, control.timeSeconds);
    }
    contentEndSeconds = lastEvent;
    sequence.durationSeconds = jmax(sequence.durationSeconds, jmax(0.01, lastEvent));
}

void PresetMidiEditor::extendDurationTo(double endTime) {
    contentEndSeconds = jmax(contentEndSeconds,
            jmin(durationLimit(), endTime));
    sequence.durationSeconds = jmax(sequence.durationSeconds,
            jmin(durationLimit(), endTime));
}

double PresetMidiEditor::minimumNoteDuration() const {
    return snapButton.getToggleState() ? gridStep() * (fixedClip ? 0.25 : 1.) : 0.01;
}

double PresetMidiEditor::resizedDuration(double start, double duration, float dx) const {
    const double raw = dx * visibleDuration() / noteGrid().getWidth();
    const double tick = minimumNoteDuration();
    const double delta = snapButton.getToggleState() ? std::round(raw / tick) * tick : raw;
    const double maximum = durationLimit() - start;
    const double minimum = fixedClip ? jmin(tick, duration) : tick;
    return delta == 0. ? duration : jlimit(jmin(minimum, maximum), maximum, duration + delta);
}

int PresetMidiEditor::noteAt(Point<float> point) const {
    const int pitch = pitchAt(point.y);
    for (size_t index = sequence.notes.size(); index > 0; --index) {
        const auto& note = sequence.notes[index - 1];
        if (note.expression.empty() ? note.pitch == pitch && noteBounds(note).contains(point)
                                    : NoteTools::contains(note.expression, noteBounds(note), point)) {
            return (int) index - 1;
        }
    }
    return -1;
}

int PresetMidiEditor::velocityNoteAt(float x) const {
    if (selectedNote >= 0 && selectedNote < (int) sequence.notes.size()
            && (tools ? std::abs(tools->velocityX(selectedNote) - x) <= 3.f
                      : std::abs(xForTime(sequence.notes[selectedNote].startSeconds) - x) <= 15.f)) {
        return selectedNote;
    }
    int closest = -1;
    float distance = 15.f;
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        const float position = tools ? tools->velocityX(index) : xForTime(sequence.notes[index].startSeconds);
        const float difference = std::abs(position - x);
        if (difference < distance) {
            distance = difference;
            closest = (int) index;
        }
    }
    return closest;
}

void PresetMidiEditor::scrubPlayback(Point<float> point) {
    const auto map = miniMap();
    const double seconds = draggingOverview
            ? sequence.durationSeconds * jlimit(0.0, 1.0,
                    (double) (point.x - map.getX()) / map.getWidth())
            : rawTimeAt(point.x);
    seekPlayback(seconds, draggingOverview);
    if (tools) {
        tools->previewAt(cursorSeconds);
    }
}

void PresetMidiEditor::seekPlayback(double seconds, bool reveal) {
    cursorSeconds = jlimit(0.0, timelineDuration(), seconds);
    if (onSeek) {
        onSeek(cursorSeconds);
    }
    if (reveal) {
        revealPlaybackCursor(cursorSeconds);
    }
    repaint();
}

bool PresetMidiEditor::resizeZone(int index, float x) const {
    const auto bounds = noteBounds(sequence.notes[(size_t) index]);
    return x >= bounds.getRight() - jmin(12.f, bounds.getWidth() * 0.4f);
}

int PresetMidiEditor::controlAt(Point<float> point) const {
    const int controller = controllerAt(point);
    if (controller < 0) {
        return -1;
    }
    int nearest = -1;
    float distance = 8.f;
    for (size_t i = 0; i < sequence.controls.size(); ++i) {
        const auto& control = sequence.controls[i];
        if (control.controller == controller) {
            const float delta = controlPosition(control).getDistanceFrom(point);
            if (delta <= distance) {
                nearest = (int) i;
                distance = delta;
            }
        }
    }
    return nearest;
}

String PresetMidiEditor::getTooltip() {
    if (noteTooltip && hoveredEvent.isNotEmpty()) {
        // Toolbar tips are immediate. Give the pointer time to settle over a note.
        return Time::getMillisecondCounter() - noteHoverStart >= 300 ? noteTooltip(hoveredEvent) : String();
    }
    return SettableTooltipClient::getTooltip();
}

void PresetMidiEditor::hoverNote(int index, Point<float> point) {
    if (index >= 0 && noteTooltip) {
        hoveredEvent = sequence.notes[index].eventId;
        noteHoverStart = Time::getMillisecondCounter();
        tipBounds = Rectangle<int>(2, 24).withCentre(point.roundToInt());
    }
}

void PresetMidiEditor::mouseExit(const MouseEvent&) {
    hoveredEvent.clear();
    if (tools) {
        tools->hover({ -1.f, -1.f });
    }
    if (hoveredSegment) {
        invalidateControls(hoveredSegment->seconds);
    }
    invalidateHandle(hoveredControl);
    hoveredSegment.reset();
    hoveredControl = -1;
    repaint();
}

void PresetMidiEditor::mouseMove(const MouseEvent& event) {
    hoveredEvent.clear();
    if (tools && tools->hover(event.position)) {
        return;
    }
    const bool selecting = onRemoveControls && event.mods.isShiftDown() && controllerAt(event.position) >= 0;
    const int hovered = selecting ? -1 : controlAt(event.position);
    const auto next = hovered < 0 && !selecting ? segmentAt(event.position) : std::nullopt;
    const bool changed = next.has_value() != hoveredSegment.has_value() || (next && hoveredSegment
            && (next->region != hoveredSegment->region || next->index != hoveredSegment->index
                    || next->onGrip != hoveredSegment->onGrip));
    if (hovered != hoveredControl || changed) {
        if (hoveredSegment) {
            invalidateControls(hoveredSegment->seconds);
        }
        hoveredSegment = next;
        if (hoveredSegment) {
            invalidateControls(hoveredSegment->seconds);
        }
        invalidateHandle(hoveredControl);
        invalidateHandle(hovered);
        hoveredControl = hovered;
        repaint();
    }
    if (selecting || hoveredSegment) {
        setMouseCursor(selecting ? MouseCursor::CrosshairCursor : MouseCursor::DraggingHandCursor);
        return;
    }
    if (hoveredControl >= 0) {
        setMouseCursor(MouseCursor::DraggingHandCursor);
        return;
    }
    if (miniMap().contains(event.position) || playbackRuler().contains(event.position)) {
        setMouseCursor(MouseCursor::LeftRightResizeCursor);
        return;
    }
    if (velocityGrid().contains(event.position)
            && velocityNoteAt(event.position.x) >= 0) {
        setMouseCursor(MouseCursor::UpDownResizeCursor);
        return;
    }
    if (noteGrid().contains(event.position)) {
        const int index = noteAt(event.position);
        if (index >= 0) {
            hoverNote(index, event.position);
            setMouseCursor(resizeZone(index, event.position.x)
                    ? MouseCursor::LeftRightResizeCursor
                    : MouseCursor::DraggingHandCursor);
            return;
        }
    }
    setMouseCursor(MouseCursor::NormalCursor);
}

void PresetMidiEditor::mouseDown(const MouseEvent& event) {
    hoveredEvent.clear();
    invalidateHandle(hoveredControl);
    invalidateHandle(selectedControl);
    if (isShowing()) {
        grabKeyboardFocus();
    }
    activeNote = -1;
    activeVelocity = -1;
    activeControl = -1;
    draggingPlayback = false;
    pendingChange = false;
    if (!event.mods.isRightButtonDown()
            && (miniMap().contains(event.position) || playbackRuler().contains(event.position))) {
        releaseAudition();
        draggingPlayback = true;
        draggingOverview = miniMap().contains(event.position);
        scrubPlayback(event.position);
        return;
    }
    if (tools && tools->press(event)) {
        return;
    }
    clearControlGesture();
    if (velocityGrid().contains(event.position)) {
        const int index = velocityNoteAt(event.position.x);
        if (index >= 0 && !event.mods.isRightButtonDown()) {
            activeVelocity = index;
            selectNote(index);
            selectedControl = -1;
            velocitySelected = true;
            gestureStart = event.position;
            originalNote = sequence.notes[(size_t) index];
            auto& note = sequence.notes[(size_t) index];
            note.velocity = velocityAt(event.position.y);
            pendingChange = note.velocity != originalNote.velocity;
            audition(note.pitch, note.velocity);
            repaint();
        }
        return;
    }
    const int controller = controllerAt(event.position);
    if (controller >= 0) {
        velocitySelected = false;
        hoveredControl = -1;
        if (!(tools && tools->expressionMode())) {
            selectNote(-1);
        }
        selectedControl = -1;
        gestureStart = event.position;
        if (event.mods.isShiftDown() && onRemoveControls) {
            updateControlBox(event.position);
            return;
        }
        selectedControl = controlAt(event.position);
        if (selectedControl >= 0) {
            if (event.mods.isRightButtonDown()) {
                publishControl(selectedControl, true);
            } else {
                activeControl = selectedControl;
                invalidateHandle(activeControl);
                repaint();
            }
            return;
        }
        activeSegment = segmentAt(event.position);
        if (activeSegment && activeSegment->onGrip && ControlCurve::resetGrip(event)) {
            activeSegment->gesture.dragging = true;
            segmentStart().bend = {};
            finishSegment();
            repaint();
            return;
        }
        if (event.mods.isPopupMenu()) {
            activeSegment.reset();
            return;
        }
        if (activeSegment) {
            invalidateControls(activeSegment->seconds);
            repaint();
            return;
        }
        editControl(event.position, controller);
        return;
    }
    if (!noteGrid().contains(event.position)) {
        return;
    }
    velocitySelected = false;
    selectedControl = -1;
    const int pitch = pitchAt(event.position.y);
    const int existing = noteAt(event.position);
    if (event.mods.isShiftDown() && !event.mods.isRightButtonDown()) {
        gestureStart = event.position;
        if (tools) {
            tools->resetGroup();
        }
        if (existing >= 0) {
            if (selectedNotes.erase(existing) == 0) {
                selectedNotes.insert(existing);
            }
            selectedNote = selectedNotes.empty() ? -1 : *selectedNotes.begin();
        } else {
            selectionBeforeBox = selectedNotes;
            selectionBox = Rectangle<float>(event.position, event.position);
        }
        repaint();
        return;
    }
    if (existing >= 0) {
        if (!isNoteSelected(existing)) {
            selectNote(existing);
        }
        selectedNote = existing;
        if (event.mods.isRightButtonDown()) {
            sequence.notes.erase(sequence.notes.begin() + existing);
            selectNote(-1);
            publish();
            return;
        }
        activeNote = existing;
        originalNote = sequence.notes[(size_t) existing];
        gestureStart = event.position;
        resizingNote = resizeZone(existing, event.position.x);
        draggedNotes.clear();
        for (const int index : selectedNotes) {
            draggedNotes.emplace_back(index, sequence.notes[(size_t) index]);
        }
        audition(originalNote.pitch, originalNote.velocity);
        repaint();
        return;
    }
    if (event.mods.isRightButtonDown() || (!fixedClip && !sequence.canAddNote())) {
        return;
    }
    const double duration = jmin(durationLimit(), lastEditedNote.has_value()
            ? lastEditedNote->durationSeconds : gridStep());
    const int velocity = lastEditedNote.has_value() ? lastEditedNote->velocity : 100;
    const double click = noteTimeAt(event.position.x);
    const double start = fixedClip ? click : jmin(click, durationLimit() - duration);
    const double length = jmin(duration, durationLimit() - start);
    if (length < 0.0001) {
        return;
    }
    sequence.notes.push_back({ pitch, velocity, start, length, fixedClip ? Uuid().toString() : String() });
    extendDurationTo(start + length);
    activeNote = (int) sequence.notes.size() - 1;
    selectNote(activeNote);
    draggedNotes = {{ activeNote, sequence.notes.back() }};
    originalNote = sequence.notes.back();
    gestureStart = event.position;
    resizingNote = false;
    pendingChange = true;
    audition(pitch, sequence.notes.back().velocity);
    repaint();
}

void PresetMidiEditor::mouseDrag(const MouseEvent& event) {
    if (tools && tools->drag(event)) {
        return;
    }
    if (controlBox) {
        updateControlBox(event.position);
        return;
    }
    if (activeSegment) {
        bendSegment(event);
        return;
    }
    if (selectionBox.has_value()) {
        updateBoxSelection(event.position);
        return;
    }
    if (draggingPlayback) {
        scrubPlayback(event.position);
        return;
    }
    if (activeVelocity >= 0) {
        auto& note = sequence.notes[(size_t) activeVelocity];
        note.velocity = event.mods.isShiftDown()
                ? jlimit(1, 127, originalNote.velocity
                        + roundToInt((gestureStart.y - event.position.y) * 0.5f))
                : velocityAt(event.position.y);
        pendingChange = pendingChange || note.velocity != originalNote.velocity;
        repaint();
        return;
    }
    if (activeControl >= 0) {
        auto& control = sequence.controls[(size_t) activeControl];
        const auto grid = controlGrid(control.controller);
        control.value = jlimit(0, 127, roundToInt(127.f
                * (grid.getBottom() - event.position.y)
                / grid.getHeight()));
        const double previousTime = control.timeSeconds;
        control.timeSeconds = limitControlTime(activeControl, timeAt(event.position.x));
        invalidateMove(activeControl, previousTime);
        pendingChange = true;
        repaint();
        return;
    }
    if (activeNote < 0) {
        return;
    }
    auto& note = sequence.notes[(size_t) activeNote];
    if (resizingNote) {
        const float dx = event.position.x - gestureStart.x;
        for (const auto& [index, original] : draggedNotes) {
            auto& resized = sequence.notes[(size_t) index];
            resized.durationSeconds = resizedDuration(original.startSeconds, original.durationSeconds, dx);
            extendDurationTo(resized.startSeconds + resized.durationSeconds);
        }
    } else {
        dragSelectedNotes(event.position);
        audition(note.pitch, note.velocity);
    }
    extendDurationTo(note.startSeconds + note.durationSeconds);
    pendingChange = pendingChange || note.durationSeconds != originalNote.durationSeconds
            || note.startSeconds != originalNote.startSeconds || note.pitch != originalNote.pitch;
    repaint();
}

void PresetMidiEditor::mouseUp(const MouseEvent&) {
    if (tools && tools->release()) {
        return;
    }
    invalidateHandle(activeControl);
    controlBox.reset();
    if (activeSegment) {
        finishSegment();
    }
    selectionBox.reset();
    selectionBeforeBox.clear();
    draggedNotes.clear();
    repaint();
    const int edited = activeVelocity >= 0 ? activeVelocity : activeNote;
    if (edited >= 0 && edited < (int) sequence.notes.size()) {
        lastEditedNote = sequence.notes[(size_t) edited];
    }
    releaseAudition();
    activeNote = -1;
    activeVelocity = -1;
    const int control = activeControl;
    activeControl = -1;
    draggingPlayback = false;
    if (pendingChange) {
        pendingChange = false;
        if (control >= 0) {
            publishControl(control, false);
        } else {
            publish();
        }
    }
}

int PresetMidiEditor::controllerAt(Point<float> point) const {
    if (!automationBounds().contains(point)) {
        return -1;
    }
    for (const int controller : controllers) {
        if (controlGrid(controller).contains(point)) {
            return controller;
        }
    }
    return -1;
}

void PresetMidiEditor::editControl(Point<float> point, int controller) {
    const auto grid = controlGrid(controller);
    if (!grid.contains(point) || !automationBounds().contains(point)) {
        return;
    }
    const int value = jlimit(0, 127, roundToInt(127.f
            * (grid.getBottom() - point.y) / grid.getHeight()));
    const double time = timeAt(point.x);
    auto existing = std::find_if(sequence.controls.begin(), sequence.controls.end(),
            [controller, time](const PresetMidiControl& control) {
                return control.controller == controller && control.timeSeconds == time;
            });
    if (existing == sequence.controls.end()) {
        if (!fixedClip && !sequence.canAddControl()) {
            return;
        }
        sequence.controls.push_back({ controller, value, time, {}, fixedClip ? Uuid().toString() : String() });
        selectedControl = (int) sequence.controls.size() - 1;
    } else {
        existing->value = value;
        selectedControl = (int) std::distance(sequence.controls.begin(), existing);
    }
    if (!(tools && tools->expressionMode())) {
        selectNote(-1);
    }
    activeControl = selectedControl;
    invalidateMove(activeControl, time);
    pendingChange = true;
    repaint();
}

bool PresetMidiEditor::keyPressed(const KeyPress& key) {
    const auto letter = CharacterFunctions::toUpperCase((juce_wchar) key.getKeyCode());
    const bool command = key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown();
    if (activeSegment || controlBox) {
        return true;
    }
    if (!boxedControls.empty()) {
        const int code = key.getKeyCode();
        if (code == KeyPress::deleteKey || code == KeyPress::backspaceKey) {
            auto indices = std::move(boxedControls);
            boxedControls.clear();
            onRemoveControls(indices);
            repaint();
            return true;
        }
        if (code == KeyPress::escapeKey) {
            boxedControls.clear();
            repaint();
            return true;
        }
        if (command && letter == 'A') {
            boxedControls.clear();
        }
    }
    if (tools && activeNote < 0 && activeVelocity < 0 && activeControl < 0 && tools->key(key)) {
        return true;
    }
    if (fixedClip && clipShortcut(key)) {
        return true;
    }
    if (command && (letter == 'Z' || letter == 'Y')) {
        if (activeNote >= 0 || activeControl >= 0 || activeVelocity >= 0) {
            return true;
        }
        releaseAudition();
        if (fixedClip) {
            return false;
        }
        if (history.restore(sequence, letter == 'Y' || key.getModifiers().isShiftDown())) {
            selectNote(-1);
            selectedControl = -1;
            lastEditedNote.reset();
            tempoValue.setText(String(sequence.tempoBpm, 1) + " BPM", dontSendNotification);
            publish();
        }
        return true;
    }
    if (CharacterFunctions::toUpperCase((juce_wchar) key.getKeyCode()) == 'A'
            && key.getModifiers().isShiftDown()
            && !key.getModifiers().isCommandDown() && !key.getModifiers().isCtrlDown()
            && !key.getModifiers().isAltDown()) {
        selectAllNotes();
        return true;
    }
    if ((key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown())
            && key.getKeyCode() == 'S' && onSaveRequest) {
        onSaveRequest();
        return true;
    }
    if (key == KeyPress::leftKey || key == KeyPress::rightKey) {
        releaseAudition();
        const double measure = gridStep() * 16.0;
        seekPlayback(cursorPosition() + (key == KeyPress::rightKey ? measure : -measure), true);
        return true;
    }
    if (key == KeyPress::backspaceKey) {
        releaseAudition();
        seekPlayback(0.0, true);
        return true;
    }
    if (key.getModifiers().isShiftDown() && !key.getModifiers().isCommandDown()
            && !key.getModifiers().isCtrlDown() && !key.getModifiers().isAltDown()
            && (key.getKeyCode() == KeyPress::upKey || key.getKeyCode() == KeyPress::downKey
                    || key.getKeyCode() == KeyPress::leftKey || key.getKeyCode() == KeyPress::rightKey)) {
        const int code = key.getKeyCode();
        const int semitones = code == KeyPress::upKey ? 1 : code == KeyPress::downKey ? -1 : 0;
        const double seconds = code == KeyPress::rightKey ? 60.0 / sequence.tempoBpm
                : code == KeyPress::leftKey ? -60.0 / sequence.tempoBpm : 0.0;
        return moveSelectedNotes(semitones, seconds);
    }
    if (key == KeyPress::spaceKey) {
        cursorSeconds = cursorPosition();
        if (onTogglePlayback) {
            onTogglePlayback();
        }
        return true;
    }
    if (key == KeyPress::deleteKey
            && selectedControl >= 0
            && selectedControl < (int) sequence.controls.size()) {
        publishControl(selectedControl, true);
        return true;
    }
    if (key == KeyPress::deleteKey
            && selectedNote >= 0 && selectedNote < (int) sequence.notes.size()) {
        releaseAudition();
        for (auto index = selectedNotes.rbegin(); index != selectedNotes.rend(); ++index) {
            sequence.notes.erase(sequence.notes.begin() + *index);
        }
        selectNote(-1);
        publish();
        return true;
    }
    if (velocitySelected && selectedNote >= 0
            && selectedNote < (int) sequence.notes.size()
            && (key == KeyPress::upKey || key == KeyPress::downKey)) {
        auto& velocity = sequence.notes[(size_t) selectedNote].velocity;
        velocity = jlimit(1, 127,
                velocity + (key == KeyPress::upKey ? 1 : -1));
        lastEditedNote = sequence.notes[(size_t) selectedNote];
        publish();
        return true;
    }
    if (key == KeyPress::escapeKey) {
        releaseAudition();
        if (onCloseRequest) {
            onCloseRequest();
        } else if (fixedClip) {
            return false;
        } else if (auto* dialog = findParentComponentOfClass<DialogWindow>()) {
            dialog->setVisible(false);
        }
        return true;
    }
    return false;
}

void PresetMidiEditor::restoreView(ViewState state) {
    viewSteps = state.steps;
    pitchCentre = state.centre;
    pitchRowHeight = state.rowHeight;
    updatePitchRange();
    timeOffsetSteps = jlimit(0., jmax(0., timelineDuration() - visibleDuration()) / gridStep(), state.offsetSteps);
    controlLayer = {};
    viewChanged();
}

Range<double> PresetMidiEditor::visibleTime() const {
    return Range<double>::withStartAndLength(timeOffset(), visibleDuration());
}

Range<int> PresetMidiEditor::visiblePitchRange() const {
    return Range<int>::withStartAndLength(lowestPitch(), visiblePitches);
}

void PresetMidiEditor::viewChanged() {
    repaint();
    if (onViewChange) {
        onViewChange();
    }
}

void PresetMidiEditor::panTo(double startSeconds, int firstPitch) {
    if (fixedClip) {
        const double end = jmax(0., timelineDuration() - visibleDuration());
        panToSteps(jlimit(0., end, startSeconds) / gridStep(), jlimit(0, 128 - visiblePitches, firstPitch));
    }
}

void PresetMidiEditor::panToSteps(double steps, int firstPitch) {
    if (steps == timeOffsetSteps && firstPitch == lowestPitch()) {
        return;
    }
    controlLayer = {};
    timeOffsetSteps = steps;
    if (firstPitch != lowestPitch()) {
        pitchCentre = firstPitch + visiblePitches / 2;
    }
    viewChanged();
}

void PresetMidiEditor::zoom(double factor, double anchor) {
    controlLayer = {};
    if (!fixedClip || factor <= 0.) {
        return;
    }
    const double steps = timelineDuration() / gridStep();
    const double previous = visibleDuration() / gridStep();
    viewSteps = jlimit(jmin(4., steps), jmin(256., steps), previous / factor);
    timeOffsetSteps = jlimit(0., jmax(0., steps - viewSteps),
            timeOffsetSteps + (previous - viewSteps) * jlimit(0., 1., anchor));
    viewChanged();
}

int PresetMidiEditor::pitchSpan(double height) const {
    return jlimit(24, 128, roundToInt(noteGrid().getHeight() / height));
}

void PresetMidiEditor::updatePitchRange() {
    if (fixedClip && getHeight() > 0) {
        if (tools && tools->pitchDetail > 0.) {
            visiblePitches = jlimit(6, 128, roundToInt(noteGrid().getHeight() / tools->pitchDetail));
        } else {
            visiblePitches = pitchSpan(pitchRowHeight);
        }
    }
}

void PresetMidiEditor::zoomPitch(double factor, float y) {
    if (factor <= 0. || noteGrid().isEmpty()) {
        return;
    }
    const auto height = (double) noteGrid().getHeight();
    const int anchor = pitchAt(y);
    const int before = visiblePitches;
    const bool detail = tools && tools->pitchMode();
    const double minimum = jlimit(height / 128., height / 24., 6.);
    const double limit = detail ? jmin(80., height / 6.) : jmin(PianoRollGrid::maximumRowHeight, height / 24.);
    const double maximum = jmax(minimum, limit);
    auto& row = detail ? tools->pitchDetail : pitchRowHeight;
    const double current = jlimit(minimum, maximum, row > 0. ? row : height / before);
    row = jlimit(minimum, maximum, current * factor);
    updatePitchRange();
    if (before != visiblePitches) {
        const int first = lowestPitch() + anchor - pitchAt(y);
        pitchCentre = jlimit(0, 128 - visiblePitches, first) + visiblePitches / 2;
        verticalWheelRemainder = 0.f;
        viewChanged();
    }
}

void PresetMidiEditor::mouseMagnify(const MouseEvent& event, float factor) {
    if (!fixedClip) {
        Component::mouseMagnify(event, factor);
        return;
    }
    if (factor != 1.f) {
        zoomAt(event, factor, isVerticalPinch && isVerticalPinch());
    }
}

void PresetMidiEditor::zoomAt(const MouseEvent& event, double factor, bool vertical) {
    const auto grid = noteGrid();
    if (!automationOnly && (vertical || event.mods.isShiftDown() || event.position.x < grid.getX())) {
        zoomPitch(factor, event.position.y);
    } else {
        zoom(factor, (event.position.x - grid.getX()) / grid.getWidth());
    }
}

void PresetMidiEditor::mouseWheelMove(
        const MouseEvent& event,
        const MouseWheelDetails& wheel) {
    if (fixedClip && (event.mods.isCommandDown() || event.mods.isCtrlDown())) {
        zoomAt(event, std::exp(wheel.deltaY * 2.f), false);
        return;
    }
    if ((tools && tools->wheel(event, wheel)) || adjustSharpness(event, wheel)) {
        return;
    }
    if (automationScroll.isVisible() && automationBounds().contains(event.position)
            && std::abs(wheel.deltaY) > std::abs(wheel.deltaX)) {
        automationScroll.mouseWheelMove(event.getEventRelativeTo(&automationScroll), wheel);
        return;
    }
    const float direction = !fixedClip && wheel.isReversed ? -1.f : 1.f;
    const bool shifted = fixedClip && event.mods.isShiftDown();
    const float dx = shifted && wheel.deltaX == 0 ? wheel.deltaY : wheel.deltaX;
    horizontalWheelRemainder -= dx * direction * 16.f;
    if (!shifted) {
        verticalWheelRemainder += wheel.deltaY * direction * 36.f;
    }
    const int horizontalSteps = (int) horizontalWheelRemainder;
    const int verticalRows = (int) verticalWheelRemainder;
    horizontalWheelRemainder -= horizontalSteps;
    verticalWheelRemainder -= verticalRows;
    const double limit = fixedClip ? jmax(0., (timelineDuration() - visibleDuration()) / gridStep())
            : maximumTimeOffsetSteps();
    const double nextTime = jlimit(0., limit, timeOffsetSteps + (fixedClip
            ? -dx * visibleDuration() / gridStep() : horizontalSteps));
    const int nextPitch = jlimit(0, 128 - visiblePitches, lowestPitch() + verticalRows);
    panToSteps(nextTime, nextPitch);
    if ((nextTime == 0 && horizontalWheelRemainder < 0.f)
            || (nextTime == limit
                    && horizontalWheelRemainder > 0.f)) {
        horizontalWheelRemainder = 0.f;
    }
    if ((nextPitch == 0 && verticalWheelRemainder < 0.f)
            || (nextPitch == 128 - visiblePitches && verticalWheelRemainder > 0.f)) {
        verticalWheelRemainder = 0.f;
    }
}

void PresetMidiEditor::publish(bool fromTool) {
    if (tools) {
        tools->updateChords();
        if (!fromTool) {
            tools->resetGroup();
        }
    }
    updateDurationRange();
    if (fixedClip) {
        notePitches = MidiPatternMiniMap::pitchRange(sequence, 1, 0);
    } else {
        history.commit(sequence);
    }
    cursorSeconds = cursorPosition();
    repaint();
    if (onChange) {
        onChange(sequence);
    }
}

}
