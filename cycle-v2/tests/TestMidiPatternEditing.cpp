#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "UI/PresetMidiEditor.h"
#include "UI/MidiPatternEditorWindow.h"

using namespace CycleV2;
using namespace juce;

namespace {

MouseEvent pointer(Component& component, Point<float> point, int flags) {
    const auto now = Time::getCurrentTime();
    return { Desktop::getInstance().getMainMouseSource(), point, ModifierKeys(flags),
            1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, now, point, now, 1, false };
}

}

TEST_CASE("MIDI box selection moves only selected notes and publishes on release",
        "[cycle-v2][midi-editing]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    phrase.notes = {{60, 100, 0.25, 0.125}, {64, 80, 0.5, 0.125}, {72, 90, 1.5, 0.25}};
    PresetMidiSequence changed;
    int publications = 0;
    PresetMidiEditor editor(phrase, [&](auto next) {
        changed = next;
        ++publications;
    });
    const auto grid = editor.noteGrid();
    const int shiftDrag = ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier;
    const Point<float> start { grid.getX() + 1.f, editor.pitchRow(64).getY() - 1.f };
    const Point<float> end { grid.getX() + grid.getWidth() * 0.4f, editor.pitchRow(60).getBottom() + 1.f };
    editor.mouseDown(pointer(editor, start, shiftDrag));
    editor.mouseDrag(pointer(editor, end, shiftDrag));
    editor.mouseUp(pointer(editor, end, shiftDrag));
    REQUIRE(publications == 0);
    editor.keyPressed(KeyPress(KeyPress::leftKey, ModifierKeys::shiftModifier, 0));
    REQUIRE(publications == 0);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::rightKey, ModifierKeys::shiftModifier, 0)));
    REQUIRE(publications == 1);
    REQUIRE(changed.notes[0].startSeconds == Catch::Approx(0.75));
    REQUIRE(changed.notes[1].startSeconds == Catch::Approx(1.0));
    REQUIRE(changed.notes[2].startSeconds == Catch::Approx(1.5));
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::upKey, ModifierKeys::shiftModifier, 0)));
    REQUIRE(changed.notes[0].pitch == 61);
    REQUIRE(changed.notes[1].pitch == 65);
    REQUIRE(changed.notes[2].pitch == 72);
    const Point<float> down { grid.getX() + grid.getWidth() * 0.4f,
            editor.pitchRow(61).getCentreY() };
    const auto middle = down.translated(grid.getWidth() * 0.0625f, 0.f);
    const auto finish = down.translated(grid.getWidth() * 0.125f, 0.f);
    const int beforeDrag = publications;
    editor.mouseDown(pointer(editor, down, ModifierKeys::leftButtonModifier));
    editor.mouseDrag(pointer(editor, middle, ModifierKeys::leftButtonModifier));
    editor.mouseDrag(pointer(editor, finish, ModifierKeys::leftButtonModifier));
    REQUIRE(publications == beforeDrag);
    editor.mouseUp(pointer(editor, finish, ModifierKeys::leftButtonModifier));
    REQUIRE(publications == beforeDrag + 1);
    REQUIRE(changed.notes[0].startSeconds == Catch::Approx(1.0));
    REQUIRE(changed.notes[1].startSeconds == Catch::Approx(1.25));
    REQUIRE(changed.notes[2].startSeconds == Catch::Approx(1.5));
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::deleteKey)));
    REQUIRE(changed.notes.size() == 1);
    REQUIRE(changed.notes[0].pitch == 72);
    const int before = publications;
    editor.keyPressed(KeyPress(KeyPress::upKey, ModifierKeys::shiftModifier, 0));
    REQUIRE(publications == before);
}

TEST_CASE("Shift A selects all notes without publishing and preserves controllers",
        "[cycle-v2][midi-editing][pattern]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    phrase.durationSeconds = 20.0;
    phrase.notes = {{60, 100, 0.0, 0.25}, {64, 80, 2.0, 0.5}, {72, 90, 16.0, 1.0}};
    phrase.controls = {{1, 100, 1.0}};
    PresetMidiSequence changed;
    int publications {};
    PresetMidiEditor editor(phrase, [&](auto edit) { changed = edit; ++publications; });
    REQUIRE(editor.keyPressed(KeyPress('A', ModifierKeys::shiftModifier, 0)));
    REQUIRE(publications == 0);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::upKey, ModifierKeys::shiftModifier, 0)));
    REQUIRE(publications == 1);
    REQUIRE(changed.notes[0].pitch == 61);
    REQUIRE(changed.notes[1].pitch == 65);
    REQUIRE(changed.notes[2].pitch == 73);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::deleteKey)));
    REQUIRE(changed.notes.empty());
    REQUIRE(changed.controls.size() == 1);
    REQUIRE(changed.controls[0].value == 100);
    REQUIRE(editor.keyPressed(KeyPress('A', ModifierKeys::shiftModifier, 0)));
    REQUIRE(publications == 2);
}

TEST_CASE("MIDI pattern draft saves only on request and cancellation retains the draft",
        "[cycle-v2][midi-editing][pattern]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    phrase.notes = {{60, 100, 0.0, 0.25}};
    int saves = 0;
    int dismissals = 0;
    std::function<void(bool)> completion;
    auto editor = std::make_unique<PresetMidiEditor>(phrase, [](auto) {});
    auto* content = editor.get();
    MidiPatternEditorWindow window(std::move(editor), phrase,
            [&](auto draft, bool closing, auto complete) {
                REQUIRE(draft.notes[0].pitch == 61);
                REQUIRE_FALSE(closing);
                ++saves;
                completion = complete;
            }, [&] { ++dismissals; });
    window.requestSave(false);
    REQUIRE(saves == 0);
    auto draft = phrase;
    draft.notes[0].pitch = 61;
    window.draftChanged(draft);
    REQUIRE(saves == 0);
    content->keyPressed(KeyPress('S', ModifierKeys::ctrlModifier, 0));
    REQUIRE(saves == 1);
    completion(false);
    REQUIRE(dismissals == 0);
    content->keyPressed(KeyPress('S', ModifierKeys::commandModifier, 0));
    REQUIRE(saves == 2);
    completion(true);
    window.closeButtonPressed();
    REQUIRE(saves == 2);
    REQUIRE(dismissals == 1);
}

TEST_CASE("Selected note edges resize independently and undo as one gesture",
        "[cycle-v2][midi-editing]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    phrase.notes = {{60, 100, 0.25, 0.5}, {64, 80, 0.5, 0.125}};
    PresetMidiSequence changed = phrase;
    int publications {};
    PresetMidiEditor editor(phrase, [&](auto next) { changed = next; ++publications; });
    editor.keyPressed(KeyPress('A', ModifierKeys::shiftModifier, 0));
    const auto grid = editor.noteGrid();
    const auto x = [&](double time) { return grid.getX() + (float) (time / 2.0) * grid.getWidth(); };
    const Point<float> edge { x(0.75) - 2.f, editor.pitchRow(60).getCentreY() };
    const auto finish = edge.translated(x(0.25) - x(0.0), 0.f);
    editor.mouseDown(pointer(editor, edge, ModifierKeys::leftButtonModifier));
    editor.mouseDrag(pointer(editor, edge.translated(20.f, 0.f), ModifierKeys::leftButtonModifier));
    editor.mouseDrag(pointer(editor, finish, ModifierKeys::leftButtonModifier));
    REQUIRE(publications == 0);
    editor.mouseUp(pointer(editor, finish, ModifierKeys::leftButtonModifier));
    REQUIRE(publications == 1);
    REQUIRE(changed.notes[0].startSeconds == phrase.notes[0].startSeconds);
    REQUIRE(changed.notes[1].startSeconds == phrase.notes[1].startSeconds);
    REQUIRE(changed.notes[0].durationSeconds == Catch::Approx(0.75));
    REQUIRE(changed.notes[1].durationSeconds == Catch::Approx(0.375));
    editor.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0));
    REQUIRE(changed.notes[0].durationSeconds == phrase.notes[0].durationSeconds);
    REQUIRE(changed.notes[1].durationSeconds == phrase.notes[1].durationSeconds);
    editor.keyPressed(KeyPress('Z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0));
    REQUIRE(changed.notes[0].durationSeconds == Catch::Approx(0.75));
    editor.keyPressed(KeyPress('A', ModifierKeys::shiftModifier, 0));
    const Point<float> newEdge { x(1.0) - 2.f, editor.pitchRow(60).getCentreY() };
    const auto shrink = newEdge.translated(x(0.0) - x(0.5), 0.f);
    editor.mouseDown(pointer(editor, newEdge, ModifierKeys::leftButtonModifier));
    editor.mouseDrag(pointer(editor, shrink, ModifierKeys::leftButtonModifier));
    editor.mouseUp(pointer(editor, shrink, ModifierKeys::leftButtonModifier));
    REQUIRE(changed.notes[0].durationSeconds == Catch::Approx(0.25));
    REQUIRE(changed.notes[1].durationSeconds == Catch::Approx(0.125));
    editor.keyPressed(KeyPress(KeyPress::deleteKey));
    REQUIRE(changed.notes.empty());
    editor.keyPressed(KeyPress('Z', ModifierKeys::ctrlModifier, 0));
    REQUIRE(changed.notes.size() == 2);
    editor.keyPressed(KeyPress('Y', ModifierKeys::ctrlModifier, 0));
    REQUIRE(changed.notes.empty());
}

TEST_CASE("Closing a changed MIDI editor does not request a save",
        "[cycle-v2][midi-editing][pattern]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    int saves {}, dismissals {};
    MidiPatternEditorWindow window(std::make_unique<PresetMidiEditor>(phrase, [](auto) {}),
            phrase, [&](auto, bool, auto) { ++saves; }, [&] { ++dismissals; });
    phrase.notes.push_back({60, 100, 0.0, 0.5});
    window.draftChanged(phrase);
    window.closeButtonPressed();
    REQUIRE(saves == 0);
    REQUIRE(dismissals == 1);
}

TEST_CASE("MIDI edit history restores automation tempo and length and replaces redo branches",
        "[cycle-v2][midi-editing]") {
    PresetMidiSequence sequence;
    sequence.notes = {{60, 100, 0.0, 0.25}};
    sequence.controls = {{1, 40, 0.0}, {74, 90, 0.5}};
    MidiEditHistory history(sequence);
    REQUIRE_FALSE(history.commit(sequence));
    sequence.tempoBpm = 90.0;
    sequence.durationSeconds = 8.0;
    sequence.notes[0].velocity = 64;
    sequence.controls.erase(sequence.controls.begin());
    REQUIRE(history.commit(sequence));
    REQUIRE(history.restore(sequence, false));
    REQUIRE(sequence.tempoBpm == 120.0);
    REQUIRE(sequence.durationSeconds == 4.0);
    REQUIRE(sequence.notes[0].velocity == 100);
    REQUIRE(sequence.controls.size() == 2);
    REQUIRE(sequence.controls[0].value == 40);
    REQUIRE_FALSE(history.commit(sequence));
    REQUIRE(history.restore(sequence, true));
    REQUIRE(sequence.tempoBpm == 90.0);
    REQUIRE(sequence.controls.size() == 1);
    REQUIRE(sequence.controls[0].controller == 74);
    REQUIRE(history.restore(sequence, false));
    sequence.controls[1].value = 12;
    REQUIRE(history.commit(sequence));
    REQUIRE_FALSE(history.restore(sequence, true));
    REQUIRE(history.restore(sequence, false));
    REQUIRE(sequence.controls[1].value == 90);
}
