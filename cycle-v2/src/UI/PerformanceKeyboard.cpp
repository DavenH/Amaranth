#include <algorithm>
#include <cmath>

#include "UI/PerformanceKeyboard.h"
#include "UI/CanvasChromePalette.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

namespace {

constexpr double automationLookaheadSeconds = 0.5;

}

PerformanceKeyboardPanel::PerformanceKeyboardPanel(
        MidiKeyboardState& state,
        MidiEventSink& sink) :
        keyboardState(state)
    ,   eventSink(sink)
    ,   keyboard(state, sink) {
    setName("PerformanceKeyboardPanel");
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    addAndMakeVisible(keyboard);
    addAndMakeVisible(waveform);
    addAndMakeVisible(octaveDown);
    addAndMakeVisible(octaveUp);
    addAndMakeVisible(noteButton);
    addAndMakeVisible(playButton);
    addAndMakeVisible(picker);
    controls.setComponentID("midiControllers");
    controls.setName("Mod Mappings");
    controls.setInterceptsMouseClicks(false, true);
    controls.addAndMakeVisible(controllerViewport);
    controllerViewport.setViewedComponent(&controllerStrip, false);
    controllerViewport.setScrollBarsShown(true, false, true, false);
    controllerViewport.setScrollBarThickness(5);
    controllerStrip.setInterceptsMouseClicks(false, true);
    controllerStrip.addAndMakeVisible(modWheel);
    playButton.setName("PerformanceKeyboard.PlaySequence");
    noteButton.setName("PerformanceKeyboard.PlayNote");
    picker.setLookAndFeel(&WorkspaceDock::menuLookAndFeel());
    picker.setName("Audition pattern");
    picker.setComponentID("audition.pattern");
    picker.setTextWhenNothingSelected("Select pattern");
    playButton.setEnabled(false);
    selectAuditionMode(false);
    playButton.setTooltip("Audition pattern (Space toggles the selected mode)");
    noteButton.setTooltip("Audition note (Space toggles the selected mode)");
    playButton.onClick = [this] { toggleAudition(true); };
    noteButton.onClick = [this] { toggleAudition(false); };

    octaveDown.setTooltip("Lower keyboard by one octave");
    octaveUp.setTooltip("Raise keyboard by one octave");
    modWheel.setTooltip("Preview modulation wheel");
    octaveDown.onClick = [this] {
        stopPlayback();
        keyboard.shiftOctave(-1);
    };
    octaveUp.onClick = [this] {
        stopPlayback();
        keyboard.shiftOctave(1);
    };
    modWheel.onValueChanged = [this](int value) {
        if (controllerValueChanged) {
            controllerValueChanged(1, value);
        } else {
            sendModWheelValue();
        }
        if (modWheelValueChanged) {
            modWheelValueChanged(value);
        }
    };
    modWheel.onGestureStarted = [this] {
        if (modWheelGestureStarted) {
            modWheelGestureStarted();
        }
        if (controllerGestureStarted) {
            controllerGestureStarted(1);
        }
    };
    modWheel.onGestureEnded = [this] {
        if (modWheelGestureEnded) {
            modWheelGestureEnded();
        }
        if (controllerGestureEnded) {
            controllerGestureEnded(1);
        }
    };
    keyboard.setPrimaryGestureStartedCallback([this] { stopPlayback(); });
    keyboard.setHighlightedNote(selectedPreviewNote);
}

Rectangle<float> PerformanceKeyboardPanel::noteBounds(int noteNumber) const {
    return keyboard.noteBounds(noteNumber).translated(
            (float) keyboard.getX(),
            (float) keyboard.getY());
}

Rectangle<float> PerformanceKeyboardPanel::octaveDownBounds() const {
    return octaveDown.getBounds().toFloat();
}

Rectangle<float> PerformanceKeyboardPanel::octaveUpBounds() const {
    return octaveUp.getBounds().toFloat();
}

Rectangle<float> PerformanceKeyboardPanel::modWheelBounds() const {
    return controls.getLocalArea(&modWheel, modWheel.getLocalBounds()).toFloat()
            .getIntersection(controllerViewport.getBounds().toFloat());
}

Rectangle<float> PerformanceKeyboardPanel::controllerBounds(int controller) const {
    if (controller == 1) {
        return modWheelBounds();
    }
    for (const auto& wheel : extraWheels) {
        if (wheel->controller() == controller) {
            return controls.getLocalArea(wheel.get(), wheel->getLocalBounds()).toFloat()
                    .getIntersection(controllerViewport.getBounds().toFloat());
        }
    }
    return {};
}

int PerformanceKeyboardPanel::controllerValue(int controller) const {
    if (controllerValueProvider) {
        return controllerValueProvider(controller);
    }
    if (controller == 1) {
        return modWheel.value();
    }
    for (const auto& wheel : extraWheels) {
        if (wheel->controller() == controller) {
            return wheel->value();
        }
    }
    return 0;
}

void PerformanceKeyboardPanel::setPreviewNote(int midiNote) {
    selectedPreviewNote = jlimit(0, 127, midiNote);
    keyboard.revealNote(selectedPreviewNote);
    keyboard.setHighlightedNote(selectedPreviewNote);
}

void PerformanceKeyboardPanel::setPreviewNoteSelectedCallback(
        std::function<void(int)> callback) {
    keyboard.setPreviewNoteSelectedCallback([this, callback = std::move(callback)](int note) {
        setPreviewNote(note);
        if (callback) {
            callback(note);
        }
    });
}

void PerformanceKeyboardPanel::setModWheelValueChangedCallback(
        std::function<void(int)> callback) {
    modWheelValueChanged = std::move(callback);
}

void PerformanceKeyboardPanel::setModWheelGestureStartedCallback(
        std::function<void()> callback) {
    modWheelGestureStarted = std::move(callback);
}

void PerformanceKeyboardPanel::setModWheelGestureEndedCallback(
        std::function<void()> callback) {
    modWheelGestureEnded = std::move(callback);
}

void PerformanceKeyboardPanel::setControllerValueChangedCallback(
        std::function<void(int, int)> callback) {
    controllerValueChanged = std::move(callback);
}

void PerformanceKeyboardPanel::setControllerGestureStartedCallback(
        std::function<void(int)> callback) {
    controllerGestureStarted = std::move(callback);
}

void PerformanceKeyboardPanel::setControllerGestureEndedCallback(
        std::function<void(int)> callback) {
    controllerGestureEnded = std::move(callback);
}

void PerformanceKeyboardPanel::setModWheelValue(int value) {
    modWheel.setValue(value, true);
}

void PerformanceKeyboardPanel::reflectControllerValue(int controller, int value) {
    if (controller == 1) {
        modWheel.setValue(value, false);
        return;
    }
    for (const auto& wheel : extraWheels) {
        if (wheel->controller() == controller) {
            wheel->setValue(value, false);
            return;
        }
    }
}

void PerformanceKeyboardPanel::setPlaybackDurationSeconds(float seconds) {
    playbackDuration = jmax(0.001f, seconds);
}

void PerformanceKeyboardPanel::setSequence(std::optional<PresetMidiSequence> nextSequence) {
    stopPlayback();
    usePatternDuration = false;
    noteOnly = false;
    sequence = std::move(nextSequence);
    playButton.setEnabled(hasSequenceNotes());
    eventSink.setPlaybackTempo(sequence ? sequence->tempoBpm : PresetMidiSequence::defaultTempoBpm);
    patternLoopDuration = sequence.has_value() ? PatternPlaybackSchedule::loopDuration(*sequence) : 0.0;
    rebuildPlaybackEvents();
}

void PerformanceKeyboardPanel::setMappedControllers(std::vector<int> controllers) {
    std::sort(controllers.begin(), controllers.end());
    controllers.erase(std::unique(controllers.begin(), controllers.end()),
            controllers.end());
    if (controllers == mappedControllers) {
        return;
    }
    mappedControllers = std::move(controllers);
    std::vector<std::unique_ptr<ModWheel>> nextWheels;
    for (const int controller : mappedControllers) {
        if (controller == 1) {
            continue;
        }
        auto wheel = std::make_unique<ModWheel>(controller);
        wheel->setValue(controllerValue(controller), false);
        wheel->setTooltip("Preview MIDI CC " + String(controller));
        wheel->onValueChanged = [this, controller](int value) {
            if (controllerValueChanged) {
                controllerValueChanged(controller, value);
            } else {
                sendControllerValue(controller, value);
            }
        };
        wheel->onGestureStarted = [this, controller] {
            if (controllerGestureStarted) {
                controllerGestureStarted(controller);
            }
        };
        wheel->onGestureEnded = [this, controller] {
            if (controllerGestureEnded) {
                controllerGestureEnded(controller);
            }
        };
        controllerStrip.addAndMakeVisible(*wheel);
        nextWheels.push_back(std::move(wheel));
    }
    extraWheels = std::move(nextWheels);
    controllerViewport.setViewPosition(0, 0);
    controls.resized();
}

bool PerformanceKeyboardPanel::hasSequenceNotes() const {
    return !noteOnly && sequence.has_value() && !sequence->notes.empty();
}

void PerformanceKeyboardPanel::rebuildPlaybackEvents(double startSeconds) {
    playbackEvents.clear();
    controlSchedulers.clear();
    if (noteOnly || !sequence.has_value()) {
        return;
    }
    auto prepared = PatternPlaybackSchedule::prepare(*sequence, startSeconds, playbackLength());
    playbackEvents = std::move(prepared.notes);
    controlSchedulers = std::move(prepared.controls);
}

double PerformanceKeyboardPanel::playbackLength() const {
    if (hasSequenceNotes()) {
        return patternLoopDuration;
    }
    return !noteOnly && sequence.has_value() && usePatternDuration
            ? sequence->durationSeconds : (double) playbackDuration;
}

bool PerformanceKeyboardPanel::startPlayback(double nowMilliseconds) {
    const double startPosition = playbackPosition < playbackLength() ? playbackPosition : 0.0;
    stopPlayback(false);
    nextPlaybackEvent = 0;
    scheduledLoopStartSeconds = 0.0;
    displayedLoopStartSeconds = 0.0;
    rebuildPlaybackEvents(startPosition);
    if (hasSequenceNotes()) {
        int lowest = 127;
        int highest = 0;
        for (const auto& note : sequence->notes) {
            lowest = jmin(lowest, note.pitch);
            highest = jmax(highest, note.pitch);
        }
        keyboard.revealRange(lowest, highest);
    }
    activePlaybackNoteCounts.fill(0);
    playbackNote = selectedPreviewNote;
    playbackPosition = startPosition;
    progress = (float) (startPosition / playbackLength());
    playbackStartedAtMilliseconds = nowMilliseconds - startPosition * 1000.0;
    const double scheduleOrigin = playbackStartedAtMilliseconds / 1000.0;
    playing = true;
    playButton.setToggleState(!noteOnly && sequence.has_value(), dontSendNotification);
    noteButton.setToggleState(!playButton.getToggleState(), dontSendNotification);
    const auto seedController = [&](int controller) {
        return eventSink.enqueueMidiMessageAt(
                MidiMessage::controllerEvent(1, controller, controllerValue(controller)),
                MidiEventSource::PerformanceKeyboard, nowMilliseconds / 1000.0);
    };
    bool seeded = seedController(1);
    for (const auto& wheel : extraWheels) {
        seeded = seedController(wheel->controller()) && seeded;
    }
    if (!seeded) {
        stopPlayback();
        return false;
    }
    if (!schedulePlaybackWindow(startPosition)) {
        stopPlayback();
        return false;
    }
    if (hasSequenceNotes() && !scheduleSequenceEvents(scheduleOrigin, playbackEvents)) {
        stopPlayback();
        return false;
    }
    if (!hasSequenceNotes()) {
        keyboardState.noteOn(1, playbackNote, 0.8f);
    }
    if (!noteOnly && sequence.has_value()) {
        dispatchSequenceEvents(startPosition);
    }
    startTimerHz(60);
    repaint();
    return true;
}

void PerformanceKeyboardPanel::seekPlayback(double seconds, double nowMilliseconds) {
    const bool resume = playing;
    stopPlayback(false);
    usePatternDuration = sequence.has_value();
    playbackPosition = jlimit(0.0, playbackLength(), seconds);
    progress = jlimit(0.f, 1.f, (float) (playbackPosition / playbackLength()));
    if (resume && playbackPosition < playbackLength()) {
        startPlayback(nowMilliseconds);
    }
    repaint();
}

void PerformanceKeyboardPanel::toggleAudition(bool pattern) {
    if (pattern && !playButton.isEnabled()) {
        return;
    }
    selectAuditionMode(pattern);
    const bool playNote = !pattern;
    if (noteOnly != playNote) {
        stopPlayback();
        noteOnly = playNote;
        if (noteOnly) {
            keyboard.revealNote(selectedPreviewNote);
        }
    }
    togglePlayback();
}

void PerformanceKeyboardPanel::selectAuditionMode(bool pattern) {
    playButton.setSelected(pattern);
    noteButton.setSelected(!pattern);
}

void PerformanceKeyboardPanel::toggleSelectedAudition() {
    toggleAudition(patternSelected());
}

void PerformanceKeyboardPanel::togglePlayback() {
    if (playing) {
        updatePlayback(Time::getMillisecondCounterHiRes());
        stopPlayback(false);
        return;
    }
    startPlayback(Time::getMillisecondCounterHiRes());
}

void PerformanceKeyboardPanel::stopPlayback(bool resetProgress) {
    stopTimer();
    if (playing && !noteOnly && sequence.has_value()) {
        eventSink.releaseMidiSource(MidiEventSource::PatternPlayback);
    }
    if (playing && !hasSequenceNotes() && playbackNote >= 0) {
        keyboardState.noteOff(1, playbackNote, 0.f);
    }
    for (int note = 0; note < 128; ++note) {
        if (activePlaybackNoteCounts[(size_t) note] > 0) {
            keyboard.mirrorSequenceNote(note, 0.f, false);
            activePlaybackNoteCounts[(size_t) note] = 0;
        }
    }
    playbackNote = -1;
    playing = false;
    playButton.setToggleState(false, dontSendNotification);
    noteButton.setToggleState(false, dontSendNotification);
    if (resetProgress) {
        progress = 0.f;
        playbackPosition = 0.0;
    }
    repaint();
}

void PerformanceKeyboardPanel::updatePlayback(double nowMilliseconds) {
    if (!playing) {
        return;
    }
    const double elapsedSeconds = jmax(
            0.0,
            (nowMilliseconds - playbackStartedAtMilliseconds) / 1000.0);
    if (!noteOnly && sequence.has_value()) {
        const double loopStart = hasSequenceNotes()
                ? std::floor(elapsedSeconds / playbackLength()) * playbackLength() : 0.0;
        if (loopStart > displayedLoopStartSeconds) {
            dispatchSequenceEvents(playbackLength());
            playbackEvents = PatternPlaybackSchedule::prepare(*sequence).notes;
            nextPlaybackEvent = 0;
            displayedLoopStartSeconds = loopStart;
        }
        dispatchSequenceEvents(elapsedSeconds - displayedLoopStartSeconds);
        if (!schedulePlaybackWindow(elapsedSeconds)) {
            stopPlayback();
            return;
        }
    }
    playbackPosition = jmin(playbackLength(), elapsedSeconds - displayedLoopStartSeconds);
    progress = (float) (playbackPosition / playbackLength());
    if (!hasSequenceNotes() && progress >= 1.f) {
        stopPlayback(false);
    }
}

void PerformanceKeyboardPanel::dispatchSequenceEvents(double elapsedSeconds) {
    while (nextPlaybackEvent < playbackEvents.size()
            && playbackEvents[nextPlaybackEvent].timeSeconds <= elapsedSeconds) {
        const MidiMessage& message = playbackEvents[nextPlaybackEvent++].message;
        if (message.isNoteOn()) {
            const int note = message.getNoteNumber();
            if (activePlaybackNoteCounts[(size_t) note]++ == 0) {
                keyboard.mirrorSequenceNote(note, message.getFloatVelocity(), true);
            }
        } else if (message.isNoteOff()) {
            const int note = message.getNoteNumber();
            if (activePlaybackNoteCounts[(size_t) note] > 0
                    && --activePlaybackNoteCounts[(size_t) note] == 0) {
                keyboard.mirrorSequenceNote(note, 0.f, false);
            }
        }
    }
}

bool PerformanceKeyboardPanel::scheduleSequenceEvents(double startSeconds,
        const std::vector<PatternPlaybackEvent>& events) {
    for (const auto& event : events) {
        if (!eventSink.enqueueMidiMessageAt(
                event.message,
                MidiEventSource::PatternPlayback,
                startSeconds + event.timeSeconds)) {
            eventSink.releaseMidiSource(MidiEventSource::PatternPlayback);
            return false;
        }
    }
    return true;
}

bool PerformanceKeyboardPanel::schedulePlaybackWindow(double elapsedSeconds) {
    const double origin = playbackStartedAtMilliseconds / 1000.0;
    const double length = playbackLength();
    const double horizon = elapsedSeconds + automationLookaheadSeconds;
    const auto beginLoop = [&](double start, double position) {
        auto prepared = PatternPlaybackSchedule::prepare(*sequence, position, length);
        scheduledLoopStartSeconds = start;
        controlSchedulers = std::move(prepared.controls);
        return scheduleSequenceEvents(origin + start, prepared.notes);
    };
    if (hasSequenceNotes()) {
        const double currentLoop = std::floor(elapsedSeconds / length) * length;
        if (currentLoop > scheduledLoopStartSeconds
                && !beginLoop(currentLoop, elapsedSeconds - currentLoop)) {
            return false;
        }
    }
    if (!scheduleControlEventsUntil(horizon - scheduledLoopStartSeconds,
            origin + scheduledLoopStartSeconds)) {
        return false;
    }
    if (hasSequenceNotes() && horizon >= scheduledLoopStartSeconds + length) {
        if (!beginLoop(scheduledLoopStartSeconds + length, 0.0)) {
            return false;
        }
        return scheduleControlEventsUntil(horizon - scheduledLoopStartSeconds,
                origin + scheduledLoopStartSeconds);
    }
    return true;
}

bool PerformanceKeyboardPanel::scheduleControlEventsUntil(
        double elapsedSeconds, double startSeconds) {
    for (auto& scheduler : controlSchedulers) {
        if (!scheduler.scheduleUntil(elapsedSeconds, startSeconds, eventSink)) {
            return false;
        }
    }
    return true;
}

void PerformanceKeyboardPanel::releaseAllNotes() {
    stopPlayback();
    keyboard.releaseAllNotes();
}

void PerformanceKeyboardPanel::timerCallback() {
    updatePlayback(Time::getMillisecondCounterHiRes());
}

void PerformanceKeyboardPanel::sendModWheelValue() {
    sendControllerValue(1, controllerValue(1));
}

void PerformanceKeyboardPanel::sendControllerValue(int controller, int value) {
    eventSink.enqueueMidiMessage(
            MidiMessage::controllerEvent(1, controller, value),
            MidiEventSource::PerformanceKeyboard);
}

}
