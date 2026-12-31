#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "Graph/GraphCompiler.h"
#include "Runtime/RealtimeGraphRenderer.h"
#include "UI/CanvasUtilityDock.h"
#include "UI/PerformanceKeyboard.h"
#include "UI/NodeCanvas.h"
#include "UI/NodePreviewRenderer.h"

using namespace CycleV2;

namespace {

class RecordingMidiSink final : public MidiEventSink {
public:
    bool enqueueMidiMessage(const MidiMessage& message, MidiEventSource source) override {
        messages.push_back(message);
        sources.push_back(source);
        timestamps.push_back(-1.0);
        return true;
    }

    bool enqueueMidiMessageAt(
            const MidiMessage& message,
            MidiEventSource source,
            double timestampSeconds) override {
        messages.push_back(message);
        sources.push_back(source);
        timestamps.push_back(timestampSeconds);
        return true;
    }

    void releaseMidiSource(MidiEventSource source) override {
        releasedSources.push_back(source);
    }

    std::vector<MidiMessage> messages;
    std::vector<MidiEventSource> sources;
    std::vector<double> timestamps;
    std::vector<MidiEventSource> releasedSources;
};

MouseEvent keyboardMouseEvent(
        Component& component,
        Point<float> position,
        ModifierKeys modifiers) {
    const Time now = Time::getCurrentTime();
    return {
            Desktop::getInstance().getMainMouseSource(),
            position,
            modifiers,
            1.f,
            0.f,
            0.f,
            0.f,
            0.f,
            &component,
            &component,
            now,
            position,
            now,
            1,
            false
    };
}

void layoutControllers(PerformanceKeyboardPanel& panel, float zoom = 0.58f) {
    const auto size = panel.controllerNodeSize() * zoom;
    panel.layoutControllers({ 0, 0, roundToInt(size.x), roundToInt(size.y) }, zoom);
}

Component* namedControl(Component& parent, const String& name) {
    if (parent.getName() == name) {
        return &parent;
    }
    for (auto* child : parent.getChildren()) {
        if (auto* match = namedControl(*child, name)) {
            return match;
        }
    }
    return nullptr;
}

}

TEST_CASE("Performance keyboard emits ordinary MIDI and keeps three octaves visible",
        "[cycle-v2][keyboard][midi]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboard keyboard(state, sink);
    keyboard.setBounds(0, 0, 480, 96);

    REQUIRE(keyboard.baseNote() == 48);
    REQUIRE(keyboard.noteLabel(48) == "C2");
    REQUIRE(keyboard.noteLabel(49).isEmpty());
    REQUIRE(keyboard.noteLabel(60) == "C3");
    REQUIRE(keyboard.noteLabel(72) == "C4");
    REQUIRE_FALSE(keyboard.noteBounds(48).isEmpty());
    REQUIRE_FALSE(keyboard.noteBounds(60).isEmpty());
    REQUIRE_FALSE(keyboard.noteBounds(72).isEmpty());
    REQUIRE_FALSE(keyboard.noteBounds(84).isEmpty());
    REQUIRE(keyboard.noteLabel(84) == "C5");
    REQUIRE(keyboard.noteBounds(85).isEmpty());
    REQUIRE(keyboard.noteBounds(47).isEmpty());

    state.noteOn(1, 60, 0.75f);
    REQUIRE(sink.messages.size() == 1);
    REQUIRE(sink.messages.back().isNoteOn());
    REQUIRE(sink.messages.back().getNoteNumber() == 60);
    REQUIRE(keyboard.heldNote() == 60);

    state.noteOff(1, 60, 0.4f);
    REQUIRE(sink.messages.size() == 2);
    REQUIRE(sink.messages.back().isNoteOff());
    REQUIRE(sink.messages.back().getNoteNumber() == 60);
    REQUIRE(keyboard.heldNote() == -1);

    state.noteOn(1, 84, 0.75f);
    REQUIRE(sink.messages.back().isNoteOn());
    REQUIRE(sink.messages.back().getNoteNumber() == 84);
    REQUIRE(keyboard.heldNote() == 84);
    state.noteOff(1, 84, 0.f);
    REQUIRE(sink.messages.back().isNoteOff());
    REQUIRE(sink.messages.back().getNoteNumber() == 84);
}

TEST_CASE("Performance keyboard octave changes release its owned notes",
        "[cycle-v2][keyboard][midi]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboard keyboard(state, sink);
    keyboard.setBounds(0, 0, 480, 96);

    state.noteOn(1, 48, 0.5f);
    keyboard.shiftOctave(1);

    REQUIRE(keyboard.baseNote() == 60);
    REQUIRE(keyboard.noteLabel(60) == "C3");
    REQUIRE(keyboard.noteLabel(72) == "C4");
    REQUIRE(keyboard.noteLabel(84) == "C5");
    REQUIRE(keyboard.heldNote() == -1);
    REQUIRE_FALSE(keyboard.noteBounds(60).isEmpty());
    REQUIRE_FALSE(keyboard.noteBounds(72).isEmpty());
    REQUIRE_FALSE(keyboard.noteBounds(84).isEmpty());
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PerformanceKeyboard);

    keyboard.shiftOctave(20);
    REQUIRE(keyboard.baseNote() == 91);
    REQUIRE_FALSE(keyboard.noteBounds(127).isEmpty());

    keyboard.revealRange(24, 96);
    REQUIRE(keyboard.baseNote() == 36);
    REQUIRE_FALSE(keyboard.noteBounds(60).isEmpty());
    keyboard.revealRange(20, 42);
    REQUIRE(keyboard.baseNote() == 12);
    REQUIRE_FALSE(keyboard.noteBounds(42).isEmpty());
}

TEST_CASE("Silver accidentals coincide with their hit targets and leave dark seams",
        "[cycle-v2][keyboard][keyboard-pixels]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboard keyboard(state, sink);
    for (const int width : { 210, 220, 359, 360, 361, 527, 528, 529 }) {
        keyboard.setSize(width, 50);
        std::vector<Rectangle<float>> accidentals;
        for (int note = keyboard.baseNote(); note <= keyboard.baseNote() + keyboard.visibleSemitones; ++note) {
            if (MidiMessage::isMidiNoteBlack(note)) {
                accidentals.push_back(keyboard.noteBounds(note));
            }
        }
        for (const float scale : { 1.f, 1.25f, 1.5f, 2.f }) {
            const auto image = keyboard.createComponentSnapshot(keyboard.getLocalBounds(), true, scale);
            INFO("width=" << width << " scale=" << scale);
            int strayPixels = 0;
            for (int x = 0; x < image.getWidth(); ++x) {
                const float keyX = (x + 0.5f) / scale;
                const bool silver = std::any_of(accidentals.begin(), accidentals.end(),
                        [keyX](auto bounds) { return bounds.contains(keyX, 4.f); });
                for (int y = 0; y < roundToInt(8.f * scale); ++y) {
                    const auto colour = image.getPixelAt(x, y);
                    strayPixels += colour.getBrightness() > (silver ? 0.94f : 0.65f) ? 1 : 0;
                }
            }
            REQUIRE(strayPixels == 0);
            for (const auto& bounds : accidentals) {
                REQUIRE(image.getPixelAt((int) (bounds.getCentreX() * scale), roundToInt(4.f * scale))
                        .getBrightness() > 0.55f);
            }
        }
    }
}

TEST_CASE("Performance keyboard right click selects preview note without sounding it",
        "[cycle-v2][keyboard][preview-note]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboard keyboard(state, sink);
    keyboard.setBounds(0, 0, 480, 96);
    int selectedNote = -1;
    keyboard.setPreviewNoteSelectedCallback([&selectedNote](int note) {
        selectedNote = note;
    });

    const MouseEvent popup = keyboardMouseEvent(
            keyboard,
            keyboard.noteBounds(60).getCentre(),
            ModifierKeys::rightButtonModifier);
    REQUIRE_FALSE(keyboard.mouseDownOnKey(60, popup));

    REQUIRE(selectedNote == 60);
    REQUIRE(keyboard.heldNote() == -1);
    REQUIRE(sink.messages.empty());
}

TEST_CASE("Performance keyboard keeps a loaded preview note visible",
        "[cycle-v2][keyboard][preview-note][preset]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setBounds(0, 0, 489, 112);

    panel.setPreviewNote(85);

    REQUIRE(panel.previewNote() == 85);
    REQUIRE(panel.baseNote() == 60);
    REQUIRE_FALSE(panel.noteBounds(85).isEmpty());
    REQUIRE(sink.messages.empty());
}

TEST_CASE("Preset phrase playback sends notes and CC through the performance MIDI path",
        "[cycle-v2][keyboard][sequence][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setBounds(0, 0, 489, 135);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.0;
    phrase.notes.push_back({ 67, 110, 0.0, 0.5 });
    phrase.notes.push_back({ 72, 90, 0.5, 0.5 });
    phrase.controls.push_back({ 1, 15, 0.0 });
    phrase.controls.push_back({ 1, 115, 1.0 });
    panel.setSequence(phrase);

    REQUIRE_FALSE(panel.noteBounds(67).isEmpty());
    REQUIRE_FALSE(panel.noteBounds(72).isEmpty());
    const double startedAt = Time::getMillisecondCounterHiRes();
    REQUIRE(panel.startPlayback(startedAt));
    const auto noteEventIndex = [&](int note, bool on) {
        for (size_t index = 0; index < sink.messages.size(); ++index) {
            const auto& message = sink.messages[index];
            if ((on ? message.isNoteOn() : message.isNoteOff())
                    && message.getNoteNumber() == note) {
                return index;
            }
        }
        return sink.messages.size();
    };
    const size_t firstOn = noteEventIndex(67, true);
    const size_t firstOff = noteEventIndex(67, false);
    const size_t secondOn = noteEventIndex(72, true);
    REQUIRE(firstOn < sink.messages.size());
    REQUIRE(firstOff < sink.messages.size());
    REQUIRE(secondOn < sink.messages.size());
    REQUIRE(sink.sources[firstOn] == MidiEventSource::PatternPlayback);
    REQUIRE(sink.sources[firstOff] == MidiEventSource::PatternPlayback);
    REQUIRE(sink.sources[secondOn] == MidiEventSource::PatternPlayback);
    REQUIRE(sink.timestamps[firstOn] == Catch::Approx(startedAt / 1000.0));
    REQUIRE(sink.timestamps[firstOff] == Catch::Approx(startedAt / 1000.0 + 0.5));
    REQUIRE(sink.timestamps[secondOn] == Catch::Approx(startedAt / 1000.0 + 0.5));
    const size_t scheduledCount = sink.messages.size();
    REQUIRE(scheduledCount > 30);
    panel.updatePlayback(startedAt + 800.0);
    REQUIRE(sink.messages.size() > scheduledCount);
    const auto matching = std::find_if(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) {
                return message.isController()
                        && message.getControllerValue() == 95;
            });
    REQUIRE(matching != sink.messages.end());
    const size_t matchingIndex = (size_t) std::distance(sink.messages.begin(), matching);
    REQUIRE(sink.timestamps[matchingIndex]
            == Catch::Approx(startedAt / 1000.0 + 0.8));
    panel.stopPlayback();
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
}

TEST_CASE("Preset automation interpolates the configured MIDI controller",
        "[cycle-v2][keyboard][sequence][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.0;
    phrase.notes.push_back({ 60, 100, 0.0, 1.5 });
    phrase.controls.push_back({ 3, 10, 0.0 });
    phrase.controls.push_back({ 3, 110, 1.0 });
    panel.setSequence(phrase);

    const double startedAt = Time::getMillisecondCounterHiRes();
    REQUIRE(panel.startPlayback(startedAt));
    const auto initialCount = sink.messages.size();
    REQUIRE(initialCount > 40);
    const auto atHalfSecond = std::find_if(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) {
                return message.isController()
                        && message.getControllerNumber() == 3
                        && message.getControllerValue() == 60;
            });
    REQUIRE(atHalfSecond != sink.messages.end());
    const size_t index = (size_t) std::distance(sink.messages.begin(), atHalfSecond);
    REQUIRE(sink.timestamps[index] == Catch::Approx(startedAt / 1000.0 + 0.5));
    panel.updatePlayback(startedAt + 500.0);
    REQUIRE(sink.messages.size() > initialCount);
}

TEST_CASE("Every automation lane sets its first value before the first note",
        "[cycle-v2][keyboard][sequence][automation][timing]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.0;
    phrase.notes.push_back({ 60, 100, 0.0, 1.0 });
    phrase.controls.push_back({ 1, 20, 0.25 });
    phrase.controls.push_back({ 1, 100, 1.0 });
    phrase.controls.push_back({ 73, 40, 0.25 });
    phrase.controls.push_back({ 73, 120, 1.0 });
    panel.setSequence(phrase);
    panel.setMappedControllers({1, 73});

    REQUIRE(panel.startPlayback(1000.0));
    // A wall-clock seed sent after this origin would overwrite the score's
    // initial CC after note-on, potentially until the next changed CC value.
    REQUIRE(sink.sources[0] == MidiEventSource::PerformanceKeyboard);
    REQUIRE(sink.sources[1] == MidiEventSource::PerformanceKeyboard);
    REQUIRE(sink.timestamps[0] == 1.0);
    REQUIRE(sink.timestamps[1] == 1.0);
    const auto firstNote = std::find_if(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) { return message.isNoteOn(); });
    REQUIRE(firstNote != sink.messages.end());
    const size_t noteIndex = (size_t) std::distance(sink.messages.begin(), firstNote);
    REQUIRE(sink.timestamps[noteIndex] == Catch::Approx(1.0));

    const auto hasInitialControl = [&](int controller, int value) {
        for (size_t index = 0; index < noteIndex; ++index) {
            const auto& message = sink.messages[index];
            if (sink.sources[index] == MidiEventSource::PatternPlayback
                    && message.isController()
                    && message.getControllerNumber() == controller
                    && message.getControllerValue() == value
                    && sink.timestamps[index] == Catch::Approx(1.0)) {
                return true;
            }
        }
        return false;
    };
    REQUIRE(hasInitialControl(1, 20));
    REQUIRE(hasInitialControl(73, 40));

    const auto laterCc73 = std::find_if(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) {
                return message.isController()
                        && message.getControllerNumber() == 73
                        && message.getControllerValue() > 40;
            });
    REQUIRE(laterCc73 != sink.messages.end());
    panel.stopPlayback();
}

TEST_CASE("Pattern automation schedules dense timestamped values ahead of UI ticks",
        "[cycle-v2][keyboard][sequence][automation][timing]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.0;
    phrase.notes.push_back({ 60, 100, 0.0, 1.5 });
    phrase.controls.push_back({ 1, 0, 0.0 });
    phrase.controls.push_back({ 1, 127, 1.0 });
    panel.setSequence(phrase);

    REQUIRE(panel.startPlayback(1000.0));
    std::vector<double> controlTimes;
    for (size_t index = 0; index < sink.messages.size(); ++index) {
        if (sink.messages[index].isController()
                && sink.sources[index] == MidiEventSource::PatternPlayback) {
            REQUIRE(sink.timestamps[index] >= 1.0);
            REQUIRE(sink.timestamps[index] <= 1.5);
            controlTimes.push_back(sink.timestamps[index]);
        }
    }
    REQUIRE(controlTimes.size() >= 50);
    for (size_t index = 1; index < controlTimes.size(); ++index) {
        REQUIRE(controlTimes[index] - controlTimes[index - 1] <= 0.011);
    }
    panel.stopPlayback();
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
}

TEST_CASE("Sequence notes retain fractional timing when the UI transport updates late",
        "[cycle-v2][keyboard][sequence][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 1.0;
    phrase.notes.push_back({ 48, 100, 0.137, 0.123 });
    phrase.notes.push_back({ 50, 80, 0.319, 0.157 });
    panel.setSequence(phrase);

    REQUIRE(panel.startPlayback(1000.0));
    REQUIRE(sink.timestamps[1] == Catch::Approx(1.137));
    REQUIRE(sink.timestamps[2] == Catch::Approx(1.260));
    REQUIRE(sink.timestamps[3] == Catch::Approx(1.319));
    REQUIRE(sink.timestamps[4] == Catch::Approx(1.476));
    REQUIRE(sink.sources[1] == MidiEventSource::PatternPlayback);
    const size_t eventCount = sink.messages.size();

    panel.updatePlayback(1700.0);
    REQUIRE(sink.messages.size() == eventCount);
    panel.stopPlayback();
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
}

TEST_CASE("Preview transport toggle stops an active sequence source",
        "[cycle-v2][keyboard][sequence][transport][stop]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 4.0;
    phrase.notes.push_back({ 60, 100, 0.0, 3.0 });
    panel.setSequence(phrase);

    panel.togglePlayback();
    REQUIRE(panel.isPlaying());
    panel.togglePlayback();
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
}

TEST_CASE("Audition buttons switch sources and stop the active voice", "[cycle-v2][keyboard][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setSize(900, 56);
    PresetMidiSequence sequence;
    sequence.notes.push_back({ 72, 95, 0., 1. });
    panel.setSequence(sequence);
    panel.setPreviewNote(60);
    auto* note = dynamic_cast<Button*>(namedControl(panel, "PerformanceKeyboard.PlayNote"));
    auto* pattern = dynamic_cast<Button*>(namedControl(panel, "PerformanceKeyboard.PlaySequence"));
    REQUIRE(note != nullptr);
    REQUIRE(pattern != nullptr);
    note->onClick();
    REQUIRE(state.isNoteOn(1, 60));
    REQUIRE_FALSE(panel.playingPattern());
    pattern->onClick();
    REQUIRE_FALSE(state.isNoteOn(1, 60));
    REQUIRE(panel.playingPattern());
    pattern->onClick();
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
}

TEST_CASE("Performance mod wheel drag controls preview CC 1 and audition start",
        "[cycle-v2][keyboard][mod-wheel][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    layoutControllers(panel);
    panel.setBounds(0, 0, 489, 140);
    std::vector<int> previewValues;
    int gestureStarts = 0;
    int gestureEnds = 0;
    panel.setModWheelValueChangedCallback([&previewValues](int value) {
        previewValues.push_back(value);
    });
    panel.setModWheelGestureStartedCallback([&gestureStarts] {
        ++gestureStarts;
    });
    panel.setModWheelGestureEndedCallback([&gestureEnds] {
        ++gestureEnds;
    });

    Component* wheel = namedControl(panel.controllerNode(), "PerformanceKeyboard.ModWheel");
    REQUIRE(wheel != nullptr);
    REQUIRE(wheel->getName() == "PerformanceKeyboard.ModWheel");

    wheel->mouseDown(keyboardMouseEvent(
            *wheel,
            { wheel->getWidth() * 0.5f, wheel->getHeight() * 0.5f },
            ModifierKeys::leftButtonModifier));
    REQUIRE(panel.modWheelValue() == 0);
    wheel->mouseDrag(keyboardMouseEvent(*wheel,
            { wheel->getWidth() * 0.5f, wheel->getHeight() * 0.5f - 16.f }, ModifierKeys::leftButtonModifier));
    wheel->mouseDrag(keyboardMouseEvent(
            *wheel,
            { wheel->getWidth() * 0.5f, wheel->getHeight() * 0.5f - 32.f },
            ModifierKeys::leftButtonModifier));
    wheel->mouseUp(keyboardMouseEvent(
            *wheel,
            { wheel->getWidth() * 0.5f, wheel->getHeight() * 0.5f - 32.f },
            {}));

    REQUIRE(panel.modWheelValue() == 127);
    REQUIRE(previewValues.size() == 2);
    REQUIRE(previewValues.front() > 0);
    REQUIRE_FALSE(sink.messages.empty());
    REQUIRE(sink.messages.back().isController());
    REQUIRE(sink.messages.back().getControllerNumber() == 1);
    REQUIRE(sink.messages.back().getControllerValue() == 127);
    REQUIRE(previewValues.back() == 127);
    REQUIRE(gestureStarts == 1);
    REQUIRE(gestureEnds == 1);

    REQUIRE(wheel->keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(panel.modWheelValue() == 126);
    REQUIRE(sink.messages.back().getControllerValue() == 126);
    REQUIRE(previewValues.back() == 126);

    REQUIRE(wheel->keyPressed(KeyPress(KeyPress::homeKey)));
    REQUIRE(panel.modWheelValue() == 0);
    REQUIRE(wheel->keyPressed(KeyPress(KeyPress::endKey)));
    REQUIRE(panel.modWheelValue() == 127);
    REQUIRE(wheel->keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(panel.modWheelValue() == 126);

    panel.setModWheelValue(40);
    wheel->mouseDown(keyboardMouseEvent(*wheel, { 22.f, 24.f },
            ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier));
    wheel->mouseDrag(keyboardMouseEvent(*wheel, { 22.f, -56.f },
            ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier));
    wheel->mouseUp(keyboardMouseEvent(*wheel, { 22.f, -56.f }, {}));
    REQUIRE(panel.modWheelValue() == 44);
    panel.setModWheelValue(126);

    panel.setPreviewNote(55);
    sink.messages.clear();
    REQUIRE(panel.startPlayback(1'000.0));
    REQUIRE(sink.messages.size() == 2);
    REQUIRE(sink.messages[0].isController());
    REQUIRE(sink.messages[0].getControllerNumber() == 1);
    REQUIRE(sink.messages[0].getControllerValue() == 126);
    REQUIRE(sink.messages[1].isNoteOn());
    REQUIRE(sink.messages[1].getNoteNumber() == 55);

    panel.stopPlayback();
    REQUIRE(sink.messages.back().isNoteOff());
    REQUIRE(sink.messages.back().getNoteNumber() == 55);
}

TEST_CASE("Shift changes MIDI dial sensitivity during one continuous drag",
        "[cycle-v2][keyboard][mod-wheel][midi-cc]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setMappedControllers({ 1, 73 });
    layoutControllers(panel);
    for (int controller : { 1, 73 }) {
        const String name = controller == 1 ? "PerformanceKeyboard.ModWheel" : "PerformanceKeyboard.CC73";
        auto* dial = namedControl(panel.controllerNode(), name);
        REQUIRE(dial != nullptr);
        panel.reflectControllerValue(controller, 40);
        int starts {};
        int ends {};
        panel.setControllerGestureStartedCallback([&](int) { ++starts; });
        panel.setControllerGestureEndedCallback([&](int) { ++ends; });
        const auto down = keyboardMouseEvent(*dial, { 22.f, 40.f }, ModifierKeys::leftButtonModifier);
        const auto drag = [&](float y, bool fine) {
            const auto mods = fine ? down.mods.withFlags(ModifierKeys::shiftModifier) : down.mods;
            const auto event = keyboardMouseEvent(*dial, down.position, mods);
            dial->mouseDrag(event.withNewPosition(Point<float>(22.f, y)));
            return panel.controllerValue(controller);
        };

        dial->mouseDown(down);
        REQUIRE(drag(32.f, false) == 72);
        REQUIRE(drag(32.f, true) == 72);
        for (int i = 1; i <= 40; ++i) {
            drag(32.f - i, true);
        }
        REQUIRE(panel.controllerValue(controller) == 74);
        REQUIRE(drag(-8.f, false) == 74);
        REQUIRE(drag(0.f, false) == 42);
        dial->mouseUp(keyboardMouseEvent(*dial, { 22.f, 0.f }, {}));
        REQUIRE(starts == 1);
        REQUIRE(ends == 1);
        REQUIRE(sink.messages.back().getControllerNumber() == controller);
        REQUIRE(sink.messages.back().getControllerValue() == 42);
    }
}

TEST_CASE("MOD and mapped CCs draw the same dial diameter as Gain at working zooms",
        "[cycle-v2][keyboard][midi-cc][ui]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setMappedControllers({ 1, 73 });
    Node gain;
    gain.kind = NodeKind::Gain;
    const auto size = naturalSizeForNode(gain);
    for (float zoom : { 0.3f, 0.45f, 0.58f, 0.8f, 1.6f, 2.4f }) {
        layoutControllers(panel, zoom);
        const Rectangle<float> bounds(size.width * zoom, size.height * zoom);
        const auto preview = NodePreviewRenderer::boundsFor(gain, bounds, zoom);
        const auto expected = OutputMeterPresentation::layout(preview, zoom).gainDial.getWidth();
        for (const auto& control : { "PerformanceKeyboard.ModWheel", "PerformanceKeyboard.CC73" }) {
            auto* wheel = namedControl(panel.controllerNode(), control);
            REQUIRE(wheel != nullptr);
            const auto image = wheel->createComponentSnapshot(wheel->getLocalBounds(), true, 2.f);
            const int y = image.getHeight() / 2;
            int left = 0;
            while (left < image.getWidth() && image.getPixelAt(left, y).getAlpha() == 0) {
                ++left;
            }
            const float diameter = (image.getWidth() - 2 * left) * 0.5f;
            REQUIRE(diameter == Catch::Approx(expected - 5.f * zoom).margin(1.5f));
        }
    }
}

TEST_CASE("Mapped CC wheels send live MIDI from the scrollable canvas node",
        "[cycle-v2][keyboard][midi-cc][ui]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    layoutControllers(panel);
    panel.setMappedControllers({ 1, 73 });
    layoutControllers(panel);
    panel.setBounds(0, 0,
            640 + 38,
            (int) CanvasUtilityDock::preferredKeyboardHeight);

    const auto ccBounds = panel.controllerBounds(73);
    REQUIRE(ccBounds.getWidth() > 44.f);
    REQUIRE(ccBounds.withPosition(0, 0) == panel.modWheelBounds().withPosition(0, 0));
    REQUIRE(ccBounds.getCentreY() == panel.modWheelBounds().getCentreY());
    REQUIRE(ccBounds.getX() == panel.modWheelBounds().getRight());
    REQUIRE(panel.noteBounds(60).getWidth() >= 10.f);

    Component* ccWheel = namedControl(panel.controllerNode(), "PerformanceKeyboard.CC73");
    REQUIRE(ccWheel != nullptr);
    ccWheel->mouseDown(keyboardMouseEvent(*ccWheel,
            { ccWheel->getWidth() * 0.5f, 0.f },
            ModifierKeys::leftButtonModifier));
    ccWheel->mouseDrag(keyboardMouseEvent(*ccWheel,
            { ccWheel->getWidth() * 0.5f, -254.f }, ModifierKeys::leftButtonModifier));
    ccWheel->mouseUp(keyboardMouseEvent(*ccWheel,
            { ccWheel->getWidth() * 0.5f, 0.f }, {}));
    REQUIRE(panel.controllerValue(73) == 127);
    REQUIRE(sink.messages.back().isController());
    REQUIRE(sink.messages.back().getControllerNumber() == 73);
    REQUIRE(sink.messages.back().getControllerValue() == 127);

    sink.messages.clear();
    REQUIRE(panel.startPlayback(1000.0));
    REQUIRE(sink.messages.size() == 3);
    REQUIRE(sink.messages[0].getControllerNumber() == 1);
    REQUIRE(sink.messages[1].getControllerNumber() == 73);
    REQUIRE(sink.messages[1].getControllerValue() == 127);
    REQUIRE(sink.messages[2].isNoteOn());
    panel.stopPlayback();

    const auto compactDock = CanvasUtilityDock::layout(
            { 0.f, 0.f, 500.f, 500.f });
    panel.setBounds(compactDock.keyboard.toNearestInt());
    REQUIRE(panel.noteBounds(60).getWidth() >= 10.f);
    auto* dial = namedControl(panel.controllerNode(), "PerformanceKeyboard.CC73");
    REQUIRE(dial != nullptr);
    auto* viewport = dial->findParentComponentOfClass<Viewport>();
    REQUIRE(viewport != nullptr);
    REQUIRE(panel.controllerNode().getLocalBounds().toFloat().contains(panel.controllerBounds(73)));
    panel.setMappedControllers({ 1, 11, 14, 15, 16, 17, 18, 19, 73, 120 });
    dial = namedControl(panel.controllerNode(), "PerformanceKeyboard.CC120");
    REQUIRE(dial != nullptr);
    viewport = dial->findParentComponentOfClass<Viewport>();
    viewport->setViewPosition(0, 10000);
    REQUIRE(panel.controllerBounds(120).getHeight() == dial->getHeight());
    REQUIRE(panel.controllerBounds(120).getBottom() <= panel.controllerNode().getHeight());
    REQUIRE(panel.modWheelBounds().isEmpty());
    REQUIRE(dial->keyPressed(KeyPress(KeyPress::endKey)));
    REQUIRE(sink.messages.back().getControllerNumber() == 120);
    REQUIRE(sink.messages.back().getControllerValue() == 127);

    panel.setMappedControllers({ 1 });
    REQUIRE(viewport->getViewPositionY() == 0);
    REQUIRE(panel.controllerNode().getLocalBounds().toFloat().contains(panel.modWheelBounds()));
}

TEST_CASE("MIDI follows the graph immediately through zoom and offscreen pan",
        "[cycle-v2][keyboard][canvas][zoom]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    NodeCanvas canvas;
    canvas.attachMidiControllers(panel);
    canvas.setSize(1280, 840);
    const auto& node = panel.controllerNode();
    const auto bounds = [&] { return canvas.getLocalArea(&node, node.getLocalBounds()); };
    const auto& viewport = canvas.canvasViewport();
    const auto initial = bounds();
    REQUIRE(node.isVisible());
    REQUIRE(canvas.getLocalBounds().contains(initial));
    const auto pointer = keyboardMouseEvent(canvas, initial.getCentre().toFloat(), {});
    const auto centre = viewport.toWorld(pointer.position);
    const auto revision = canvas.documentRevisionForAutomation();
    for (const float zoom : { 0.3f, 1.6f }) {
        canvas.mouseMagnify(pointer, zoom / viewport.getZoom());
        REQUIRE(bounds().getWidth() == Catch::Approx(panel.controllerNodeSize().x * zoom).margin(1));
        REQUIRE(bounds().getHeight() == Catch::Approx(panel.controllerNodeSize().y * zoom).margin(1));
        REQUIRE(bounds().getCentre().toFloat().getDistanceFrom(viewport.toScreen(centre)) < 5.f);
    }

    const auto beforePan = bounds();
    MouseWheelDetails wheel {};
    wheel.deltaX = -3.f;
    canvas.mouseWheelMove(pointer, wheel);
    REQUIRE_FALSE(node.isVisible());
    REQUIRE(bounds().getRight() < 0);
    wheel.deltaX = 3.f;
    canvas.mouseWheelMove(pointer, wheel);
    REQUIRE(node.isVisible());
    REQUIRE(bounds() == beforePan);
    REQUIRE(canvas.documentRevisionForAutomation() == revision);
}

TEST_CASE("Controller mappings leave the keys and waveform fixed", "[cycle-v2][keyboard][performance-layout]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setSize(1240, 56);
    layoutControllers(panel);
    const auto waveform = panel.waveformPreview().getBounds();
    const auto key = panel.noteBounds(60);
    REQUIRE(waveform.getWidth() >= 320);
    REQUIRE(waveform.getRight() == panel.getWidth() - 12);
    REQUIRE(waveform.getX() > panel.octaveUpBounds().getRight() + 6);
    REQUIRE(panel.notePlayBounds().getX() > 4);
    REQUIRE(waveform.getCentreY() == panel.getHeight() / 2);
    const auto chooser = panel.patternPicker().getBounds();
    REQUIRE(chooser.getCentreY() == panel.getHeight() / 2);
    REQUIRE(panel.playBounds().getCentreY() == chooser.getCentreY());
    REQUIRE(panel.notePlayBounds().getCentreY() == chooser.getCentreY());
    REQUIRE(panel.playBounds().getX() - panel.notePlayBounds().getRight()
            == chooser.getX() - panel.playBounds().getRight());
    REQUIRE(panel.octaveDownBounds().getY() == panel.octaveUpBounds().getBottom());
    REQUIRE(panel.octaveDownBounds().getX() == panel.octaveUpBounds().getX());
    REQUIRE(panel.octaveDownBounds().getX() > key.getRight());
    const auto play = panel.playBounds();
    panel.setMappedControllers({ 1, 11, 73, 74, 75 });
    REQUIRE(panel.waveformPreview().getBounds() == waveform);
    REQUIRE(panel.noteBounds(60) == key);
    layoutControllers(panel);
    REQUIRE(panel.controllerBounds(73).getX() > panel.modWheelBounds().getX());
    REQUIRE(panel.playBounds() == play);
    REQUIRE(panel.patternPicker().getBounds() == chooser);
    for (const int width : { 900, 1240, 1490 }) {
        panel.setSize(width, 56);
        const auto first = panel.noteBounds(panel.baseNote());
        const auto last = panel.noteBounds(panel.highestNote());
        REQUIRE(first.getY() == 0.f);
        REQUIRE(first.getHeight() == 50.f);
        REQUIRE(first.getBottom() == panel.octaveDownBounds().getBottom());
        REQUIRE(last.getY() == 0.f);
        REQUIRE(first.getUnion(last).getCentreX() == Catch::Approx(width * 0.5f).margin(1));
        REQUIRE(panel.presetBounds().getRight() < panel.notePlayBounds().getX());
        REQUIRE(panel.patternPicker().getRight() < first.getX());
        REQUIRE(panel.octaveUpBounds().getX() >= last.getRight());
        REQUIRE(panel.waveformPreview().getX() > panel.octaveUpBounds().getRight());
        REQUIRE(panel.waveformPreview().getWidth() > 220);
    }
}

TEST_CASE("Performance keyboard preview transport follows its configured duration",
        "[cycle-v2][keyboard][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setBounds(0, 0, 489, 140);
    panel.setPreviewNote(55);
    panel.setPlaybackDurationSeconds(2.f);

    REQUIRE(panel.startPlayback(1'000.0));
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.previewNote() == 55);
    REQUIRE(panel.playbackProgress() == 0.f);
    REQUIRE(sink.messages.back().isNoteOn());
    REQUIRE(sink.messages.back().getNoteNumber() == 55);

    panel.updatePlayback(2'000.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.playbackProgress() == Catch::Approx(0.5f));

    panel.updatePlayback(3'000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(panel.playbackProgress() == 1.f);
    REQUIRE(sink.messages.back().isNoteOff());
    REQUIRE(sink.messages.back().getNoteNumber() == 55);

    const size_t messageCount = sink.messages.size();
    panel.setPreviewNote(64);
    REQUIRE(panel.previewNote() == 64);
    REQUIRE(sink.messages.size() == messageCount);
}

TEST_CASE("Note patterns loop after their last measure without trailing roll padding",
        "[cycle-v2][keyboard][sequence][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 10.0;
    phrase.notes.push_back({ 60, 100, 0.0, 0.5 });
    phrase.controls = {{1, 20, 0.0}, {1, 100, 8.0}};
    panel.setSequence(phrase);
    REQUIRE(panel.startPlayback(1000.0));
    panel.updatePlayback(2000.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.heldNote() == -1);
    REQUIRE(panel.playbackProgress() == Catch::Approx(0.5f));
    REQUIRE(std::count(sink.releasedSources.begin(), sink.releasedSources.end(),
            MidiEventSource::PatternPlayback) == 0);
    panel.updatePlayback(2500.0);
    int noteOns = 0;
    for (size_t index = 0; index < sink.messages.size(); ++index) {
        if (sink.messages[index].isNoteOn()) {
            REQUIRE(sink.timestamps[index] == Catch::Approx(1.0 + 2.0 * noteOns));
            ++noteOns;
        }
    }
    REQUIRE(noteOns == 2); // Next note-on is queued before the measure ends.
    panel.updatePlayback(3001.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.heldNote() == 60);
    REQUIRE(panel.playbackPositionSeconds() == Catch::Approx(0.001));
    panel.updatePlayback(12000.0); // Skip expired loops after a stalled UI tick.
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.playbackPositionSeconds() == Catch::Approx(1.0));
    REQUIRE(panel.heldNote() == -1);
    panel.updatePlayback(12500.0);
    bool nextLoopQueued = false;
    for (size_t index = 0; index < sink.messages.size(); ++index) {
        nextLoopQueued |= sink.messages[index].isNoteOn() && sink.timestamps[index] == 13.0;
    }
    REQUIRE(nextLoopQueued);
    panel.stopPlayback();
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
    const auto eventCount = sink.messages.size();
    panel.updatePlayback(14000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(sink.messages.size() == eventCount);
}

TEST_CASE("A roll without notes auditions the selected key for audition length",
        "[cycle-v2][keyboard][sequence][transport]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setPreviewNote(55);
    panel.setPlaybackDurationSeconds(2.f);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 10.0;
    phrase.controls.push_back({ 1, 20, 0.0 });
    panel.setSequence(phrase);

    REQUIRE(panel.startPlayback(1'000.0));
    REQUIRE(std::any_of(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) {
                return message.isController()
                        && message.getControllerNumber() == 1
                        && message.getControllerValue() == 20;
            }));
    REQUIRE(panel.heldNote() == 55);
    panel.updatePlayback(2'000.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.playbackProgress() == Catch::Approx(0.5f));
    panel.updatePlayback(3'000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(panel.playbackProgress() == 1.f);
    REQUIRE(sink.messages.back().isNoteOff());
}

TEST_CASE("Preview transport duration uses the longest Voice Context",
        "[cycle-v2][keyboard][transport][voice-context]") {
    GraphExecutionPlan plan;
    CompiledVoiceContext shortVoice;
    shortVoice.voiceDurationSeconds = 0.75f;
    CompiledVoiceContext longVoice;
    longVoice.voiceDurationSeconds = 2.5f;
    plan.voiceContexts = { shortVoice, longVoice };

    REQUIRE(RealtimeGraphRenderer::maximumVoiceDurationSeconds(plan)
            == Catch::Approx(2.5f));
    REQUIRE(RealtimeGraphRenderer::maximumVoiceDurationSeconds({}) == 1.f);
}

TEST_CASE("Canvas legend sits above the shared console and reference tray footer",
        "[cycle-v2][canvas][utility-dock][layout]") {
    for (const float width : { 500.f, 1200.f }) {
        const Rectangle<float> content(0.f, 0.f, width, 700.f);
        const auto layout = CanvasUtilityDock::layout(content);
        REQUIRE(layout.keyboard.getWidth() == width);
        REQUIRE(layout.keyboard.getHeight() == CanvasUtilityDock::preferredKeyboardHeight);
        REQUIRE(layout.keyboard.getY() == content.getY());
        REQUIRE(layout.footer.getBottom() == content.getBottom());
        REQUIRE(layout.footer.getHeight() == 30.f);
        REQUIRE(layout.status.getX() == content.getX() + CanvasUtilityDock::margin);
        REQUIRE(layout.legend.getRight() == content.getRight() - CanvasUtilityDock::margin);
        REQUIRE(layout.legend.getBottom() == layout.footer.getY());
        REQUIRE(layout.legend.getHeight() == CanvasUtilityDock::preferredLegendHeight);
        REQUIRE(layout.referenceTray.getRight() == layout.legend.getRight());
        REQUIRE(layout.status.getRight() + CanvasUtilityDock::gap == layout.referenceTray.getX());
        REQUIRE(layout.status.getCentreY() == layout.referenceTray.getCentreY());
        REQUIRE(layout.status.getHeight() == 28.f);
        REQUIRE_FALSE(layout.status.intersects(layout.keyboard));
        REQUIRE(layout.footer.contains(layout.status));
        REQUIRE(layout.footer.contains(layout.referenceTray));
        REQUIRE_FALSE(layout.footer.intersects(layout.legend));
    }
}

TEST_CASE("Pattern seeks are silent while stopped and resume overlapping notes at current automation",
        "[cycle-v2][keyboard][sequence][seek]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 4.0;
    phrase.notes = {{60, 90, 0.0, 1.0}, {64, 100, 0.5, 2.0}, {67, 80, 1.0, 1.0}};
    phrase.controls = {{1, 0, 0.0}, {1, 100, 2.0}, {73, 120, 0.0}, {73, 20, 2.0}};
    panel.setSequence(phrase);
    panel.seekPlayback(1.0, 2000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(panel.playbackPositionSeconds() == 1.0);
    REQUIRE(sink.messages.empty());
    REQUIRE(panel.startPlayback(3000.0));
    int noteOns = 0;
    for (size_t index = 0; index < sink.messages.size(); ++index) {
        if (sink.sources[index] != MidiEventSource::PatternPlayback) {
            continue;
        }
        REQUIRE(sink.timestamps[index] >= 3.0);
        const auto& message = sink.messages[index];
        if (message.isNoteOn()) {
            REQUIRE(message.getNoteNumber() != 60);
            REQUIRE(sink.timestamps[index] == 3.0);
            ++noteOns;
        }
    }
    REQUIRE(noteOns == 2);
    const auto firstController = std::find_if(sink.messages.begin(), sink.messages.end(),
            [](const MidiMessage& message) { return message.isController() && message.getControllerValue() == 50; });
    REQUIRE(firstController != sink.messages.end());
    REQUIRE(panel.playbackProgress() == Catch::Approx(0.25));

    sink.messages.clear();
    sink.sources.clear();
    sink.timestamps.clear();
    panel.seekPlayback(2.25, 4000.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(sink.releasedSources.back() == MidiEventSource::PatternPlayback);
    REQUIRE(panel.playbackPositionSeconds() == 2.25);
    noteOns = 0;
    for (size_t index = 0; index < sink.messages.size(); ++index) {
        if (sink.messages[index].isNoteOn()) {
            REQUIRE(sink.messages[index].getNoteNumber() == 64);
            REQUIRE(sink.timestamps[index] == 4.0);
            ++noteOns;
        }
        if (sink.messages[index].isNoteOff()) {
            REQUIRE(sink.timestamps[index] == 4.25);
        }
    }
    REQUIRE(noteOns == 1);
    panel.updatePlayback(4250.0);
    REQUIRE(panel.playbackPositionSeconds() == 2.5);
    REQUIRE(panel.heldNote() == -1);
    panel.stopPlayback(false);
    REQUIRE(panel.startPlayback(5000.0));
    REQUIRE(panel.playbackPositionSeconds() == 2.5);
    panel.seekPlayback(4.0, 6000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(panel.playbackPositionSeconds() == 4.0);
    REQUIRE(panel.startPlayback(7000.0));
    REQUIRE(panel.playbackPositionSeconds() == 0.0);
}

TEST_CASE("Explicit seeking uses the full controller-only pattern timeline",
        "[cycle-v2][keyboard][sequence][seek]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    RecordingMidiSink sink;
    PerformanceKeyboardPanel panel(state, sink);
    panel.setPreviewNote(55);
    panel.setPlaybackDurationSeconds(2.f);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 10.0;
    phrase.controls = {{1, 20, 0.0}, {1, 100, 10.0}};
    panel.setSequence(phrase);
    panel.seekPlayback(7.0, 1000.0);
    REQUIRE(sink.messages.empty());
    REQUIRE(panel.playbackProgress() == Catch::Approx(0.7));
    REQUIRE(panel.startPlayback(2000.0));
    REQUIRE(panel.playbackPositionSeconds() == 7.0);
    REQUIRE(panel.heldNote() == 55);
    panel.updatePlayback(4000.0);
    REQUIRE(panel.isPlaying());
    REQUIRE(panel.playbackPositionSeconds() == 9.0);
    panel.updatePlayback(5000.0);
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(panel.playbackPositionSeconds() == 10.0);
}
