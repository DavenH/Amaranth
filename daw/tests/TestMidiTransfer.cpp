#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Commands/Session.h"
#include "Project/History.h"
#include "Project/MidiMerge.h"
#include "UI/MidiTransferView.h"
#include "UI/Workspace.h"

namespace {

using namespace juce;
using namespace Daw;

var note(String id, int pitch, int velocity = 100, double beat = 0.) {
    return object({ { "eventId", id }, { "pitch", pitch }, { "velocity", velocity },
            { "beat", beat }, { "duration", .5 } });
}

var take(String id, String field, String side) {
    return object({ { "eventId", id }, { "field", field }, { "take", side } });
}

TEST_CASE("MIDI retrieval combines independent fields and preserves unrelated coincident notes", "[daw][transfer]") {
    const var base = Array<var> { note("a", 60), note("b", 60), note("gone", 65) };
    const var before = Array<var> { note("b", 60), note("a", 60, 96, 1.), note("gone", 65), note("local", 55) };
    const var source = Array<var> { note("a", 67), note("b", 62), note("new", 62) };
    const auto original = before.clone();
    auto proposal = MidiMerge::prepare(base, before, source,
            object({ { "eventIds", Array<var> { "a", "gone", "new" } } }));
    REQUIRE(proposal.unresolved == 0);
    REQUIRE(proposal.accepted.size() == 3);
    const var expected = Array<var> { note("b", 60), note("a", 67, 96, 1.), note("local", 55), note("new", 62) };
    REQUIRE(JSONUtils::deepEqual(var(proposal.notes), expected));
    REQUIRE(JSONUtils::deepEqual(before, original));
    REQUIRE(MidiMerge::prepare(base, expected, source, {}).accepted.size() == 1);
}

TEST_CASE("Divergent additions, deletions and same-field changes require explicit decisions", "[daw][transfer]") {
    const var base = Array<var> { note("a", 60), note("b", 60), note("c", 61) };
    const var current = Array<var> { note("a", 61, 80), note("b", 61), note("d", 65) };
    const var source = Array<var> { note("a", 62, 90, 2.), note("c", 64), note("d", 66) };
    const auto unresolved = MidiMerge::prepare(base, current, source, {});
    REQUIRE(unresolved.unresolved == 5);
    REQUIRE(unresolved.accepted.size() == 1);
    const auto choices = object({ { "resolutions", Array<var> {
        take("a", "pitch", "current"), take("a", "velocity", "incoming"), take("b", "note", "incoming"),
        take("c", "note", "incoming"), take("d", "note", "current") } } });
    const auto merged = MidiMerge::prepare(base, current, source, choices);
    REQUIRE(merged.unresolved == 0);
    REQUIRE(merged.accepted.size() == 4);
    const var expected = Array<var> { note("a", 61, 90, 2.), note("d", 65), note("c", 64) };
    REQUIRE(JSONUtils::deepEqual(var(merged.notes), expected));
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, source, source, choices), String);
}

TEST_CASE("MIDI merge respects defaults and rejects ambiguous event selections", "[daw][transfer]") {
    auto implicit = note("a", 64);
    implicit.getDynamicObject()->removeProperty("velocity");
    const var source = Array<var> { implicit };
    const var base = Array<var> { note("a", 64) };
    const var local = Array<var> { note("a", 64, 70) };
    REQUIRE(MidiMerge::prepare(base, local, source, {}).accepted.isEmpty());
    REQUIRE(MidiMerge::prepare(local, local, source, {}).notes[0].hasProperty("velocity") == false);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, Array<var> { implicit, implicit }, {}), String);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, source, object({ { "eventIds", Array<var> { "missing" } } })), String);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, source, object({ { "eventIds", Array<var>() } })), String);
}

struct TransferFixture {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache { ".xml" };
    TemporaryFile folder;
    Catalog catalog { cache.getFile() };
    Session session { catalog, {}, folder.getFile() };

    var run(const var& command) {
        const auto answer = session.dispatch(command);
        INFO(answer["message"].toString().toStdString());
        REQUIRE((bool) answer["ok"]);
        return answer["data"];
    }

    void start() {
        run(object({ { "type", "addTrack" }, { "trackId", "drums" } }));
        run(object({ { "type", "createClip" }, { "trackId", "drums" }, { "clipId", "fill" },
                { "startBeat", 4 }, { "lengthBeats", 4 }, { "notes", Array<var> { note("a", 60), note("b", 62) } } }));
    }

    var edits() {
        return run(object({ { "type", "inspectEditHistory" } }))["entries"];
    }

    var history() {
        return run(object({ { "type", "inspectHistory" } }))["revisions"];
    }

    var tip() {
        const auto list = edits();
        return object({ { "editId", list[list.size() - 1]["id"] } });
    }

    var pin(const String& name) {
        const auto saved = run(object({ { "type", "createVersion" }, { "name", name } }));
        return object({ { "revisionId", saved["revisionId"] } });
    }

    void set(int pitch, int velocity, int other = 62) {
        run(object({ { "type", "setNotes" }, { "clipId", "fill" },
                { "notes", Array<var> { note("a", pitch, velocity), note("b", other) } } }));
    }

    var lane(const String& id = "fill") {
        return locate(session.project(), id)["notes"];
    }

    var merge(const var& from, const var& to) {
        return object({ { "type", "previewMidiTransfer" }, { "from", from }, { "to", to }, { "clipId", "fill" } });
    }

    var apply(const var& preview, bool linked = false) {
        return object({ { "type", "applyMidiTransfer" }, { "proposalId", preview["proposalId"] },
                { "includeLinked", linked } });
    }
};

TEST_CASE_METHOD(TransferFixture, "Recover one abandoned MIDI change across linked placements with one undo",
        "[daw][transfer]") {
    start();
    const auto from = tip();
    set(65, 100, 67);
    const auto to = tip();
    run(object({ { "type", "undo" } }));
    set(60, 85);
    run(object({ { "type", "duplicateClip" }, { "clipId", "fill" }, { "newId", "repeat" } }));
    run(object({ { "type", "resizeClip" }, { "clipId", "repeat" }, { "offset", 1. }, { "lengthBeats", 3. } }));
    const auto selected = session.selection();
    const auto revision = session.revision();
    auto request = merge(from, to);
    request.getDynamicObject()->setProperty("eventIds", Array<var> { "a" });
    auto preview = run(request);
    REQUIRE(preview["placements"].size() == 2);
    REQUIRE(preview["accepted"].size() == 1);
    REQUIRE_FALSE((bool) session.dispatch(apply(preview))["ok"]);
    REQUIRE(history().size() == 0);
    REQUIRE(session.revision() == revision);
    REQUIRE((int) lane()[0]["pitch"] == 60);
    preview["notes"][0].getDynamicObject()->setProperty("velocity", 1);
    preview["accepted"][0].getDynamicObject()->setProperty("field", "velocity");
    const auto result = run(apply(preview, true));
    REQUIRE(session.revision() == revision + 1);
    REQUIRE(session.selection() == selected);
    REQUIRE((int) lane()[0]["pitch"] == 65);
    REQUIRE((int) lane()[0]["velocity"] == 85);
    REQUIRE((int) lane()[1]["pitch"] == 62);
    REQUIRE(lane().getArray() == lane("repeat").getArray());
    REQUIRE((double) locate(session.project(), "repeat")["offset"] == 1.);
    REQUIRE((bool) session.dispatch(apply(preview, true))["ok"] == false);
    const auto journal = edits();
    REQUIRE(journal[journal.size() - 1]["operation"].toString() == "applyMidiTransfer");
    const auto revisions = history();
    REQUIRE(revisions.size() == 2);
    REQUIRE(revisions[1]["parent"] == result["checkpoint"]);
    REQUIRE(revisions[1]["id"] == result["revisionId"]);
    REQUIRE(revisions[1]["midiTransfer"]["accepted"][0]["field"].toString() == "pitch");
    REQUIRE(revisions[1]["midiTransfer"]["to"]["editId"] == to["editId"]);
    REQUIRE_FALSE(run(request).hasProperty("proposalId"));
    run(object({ { "type", "undo" } }));
    REQUIRE((int) lane("repeat")[0]["pitch"] == 60);
    run(object({ { "type", "redo" } }));
    REQUIRE((int) lane("repeat")[0]["pitch"] == 65);
    run(object({ { "type", "restoreVersion" }, { "revisionId", result["checkpoint"] } }));
    REQUIRE((int) lane()[0]["pitch"] == 60);
    REQUIRE((int) lane()[0]["velocity"] == 85);
}

TEST_CASE_METHOD(TransferFixture, "Merging a variation preserves its source and rejects unresolved and stale proposals",
        "[daw][transfer]") {
    start();
    const auto from = pin("Start");
    run(object({ { "type", "createVariation" }, { "name", "Alternate" } }));
    set(63, 100, 70);
    const auto to = pin("Fill");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    set(65, 80);
    const auto prior = history();
    auto request = merge(from, to);
    auto preview = run(request);
    REQUIRE((int) preview["unresolved"] == 1);
    REQUIRE(preview["conflicts"][0]["field"].toString() == "pitch");
    REQUIRE_FALSE(preview.hasProperty("proposalId"));
    REQUIRE_FALSE((bool) session.dispatch(apply(preview))["ok"]);
    request.getDynamicObject()->setProperty("resolutions", Array<var> { take("a", "pitch", "current") });
    preview = run(request);
    REQUIRE(preview.hasProperty("proposalId"));
    run(object({ { "type", "setTempo" }, { "tempo", 111. } }));
    REQUIRE_FALSE((bool) session.dispatch(apply(preview))["ok"]);
    REQUIRE(JSONUtils::deepEqual(history(), prior));
    preview = run(request);
    run(apply(preview));
    REQUIRE((int) lane()[0]["pitch"] == 65);
    REQUIRE((int) lane()[0]["velocity"] == 80);
    REQUIRE((int) lane()[1]["pitch"] == 70);
    REQUIRE((double) session.project()["tempo"] == 111.);
    const auto records = history();
    REQUIRE(records[records.size() - 1]["midiTransfer"]["accepted"].size() == 1);
    run(object({ { "type", "switchVariation" }, { "name", "Alternate" } }));
    REQUIRE((int) lane()[0]["pitch"] == 63);
    REQUIRE((int) lane()[0]["velocity"] == 100);
}

TEST_CASE_METHOD(TransferFixture, "Direct retrieval needs an explicit scope and refuses unsafe history writes",
        "[daw][transfer]") {
    start();
    const auto initial = tip();
    set(70, 95, 71);
    auto request = object({ { "type", "previewMidiTransfer" }, { "mode", "restore" },
            { "clipId", "fill" }, { "to", initial } });
    REQUIRE_FALSE((bool) session.dispatch(request)["ok"]);
    request.getDynamicObject()->setProperty("eventIds", Array<var> { "a" });
    auto preview = run(request);
    REQUIRE((int) preview["notes"][1]["pitch"] == 71);
    const auto newer = run(request);
    REQUIRE_FALSE((bool) session.dispatch(apply(preview))["ok"]);
    REQUIRE(folder.getFile().replaceWithText("occupied"));
    const auto before = session.revision();
    REQUIRE_FALSE((bool) session.dispatch(apply(newer))["ok"]);
    REQUIRE(session.revision() == before);
    REQUIRE((int) lane()[0]["pitch"] == 70);
    REQUIRE(folder.getFile().deleteFile());
    run(apply(newer));
    REQUIRE((int) lane()[0]["pitch"] == 60);
    REQUIRE((int) lane()[1]["pitch"] == 71);
}

TEST_CASE_METHOD(TransferFixture, "Audition a merged pattern without editing the live transport or undo",
        "[daw][transfer][audition]") {
    start();
    const auto from = tip();
    set(68, 100);
    const auto to = tip();
    set(60, 84);
    const auto request = merge(from, to);
    const auto preview = run(request);
    const auto revision = session.revision();
    const auto original = edits();
    session.audio().seek(4., true);
    auto listen = object({ { "type", "auditionMidiTransfer" }, { "proposalId", preview["proposalId"] } });
    REQUIRE((bool) run(listen)["active"]);
    REQUIRE(&session.transport() != &session.audio());
    const auto notes = locate(session.transportProject(), "fill")["notes"];
    REQUIRE((int) notes[0]["pitch"] == 68);
    REQUIRE((int) notes[0]["velocity"] == 84);
    REQUIRE((int) lane()[0]["pitch"] == 60);
    REQUIRE(session.transport().playing.load());
    run(object({ { "type", "stopMidiAudition" } }));
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE(session.audio().playing.load());
    REQUIRE(session.revision() == revision);
    REQUIRE(JSONUtils::deepEqual(edits(), original));
    REQUIRE(history().size() == 0);
    run(listen);
    const auto next = run(request);
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE_FALSE((bool) session.dispatch(listen)["ok"]);
    listen.getDynamicObject()->setProperty("proposalId", next["proposalId"]);
    run(listen);
    run(apply(next));
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE((int) lane()[0]["pitch"] == 68);
    REQUIRE_FALSE((bool) session.dispatch(listen)["ok"]);
    run(object({ { "type", "undo" } }));
    REQUIRE((int) lane()[0]["pitch"] == 60);
    REQUIRE((int) lane()[0]["velocity"] == 84);
}

TEST_CASE_METHOD(TransferFixture, "A second branch merge advances only accepted fields from the same fork",
        "[daw][transfer]") {
    start();
    const auto origin = pin("Start");
    run(object({ { "type", "createVariation" }, { "name", "Cut" } }));
    set(63, 100, 70);
    const auto first = pin("First");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    set(60, 88);
    auto request = object({ { "type", "previewMidiTransfer" }, { "clipId", "fill" },
            { "to", first }, { "eventIds", Array<var> { "a" } } });
    const auto preview = run(request);
    REQUIRE(preview["from"]["revisionId"] == origin["revisionId"]);
    run(apply(preview));
    REQUIRE((int) lane()[1]["pitch"] == 62);
    run(object({ { "type", "switchVariation" }, { "name", "Cut" } }));
    set(65, 100, 70);
    const auto second = pin("Second");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    request.getDynamicObject()->removeProperty("eventIds");
    request.getDynamicObject()->setProperty("to", second);
    const auto update = run(request);
    REQUIRE((int) update["unresolved"] == 0);
    REQUIRE(update["accepted"].size() == 2);
    run(apply(update));
    REQUIRE((int) lane()[0]["pitch"] == 65);
    REQUIRE((int) lane()[0]["velocity"] == 88);
    REQUIRE((int) lane()[1]["pitch"] == 70);
    set(69, 88, 70);
    REQUIRE_FALSE(run(request).hasProperty("proposalId"));
    run(object({ { "type", "switchVariation" }, { "name", "Cut" } }));
    set(66, 100, 70);
    request.getDynamicObject()->setProperty("to", pin("Third"));
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    const auto conflict = run(request);
    REQUIRE((int) conflict["unresolved"] == 1);
    REQUIRE((int) conflict["conflicts"][0]["base"] == 65);
    REQUIRE((int) conflict["conflicts"][0]["current"] == 69);
    REQUIRE((int) conflict["conflicts"][0]["incoming"] == 66);
}

TEST_CASE_METHOD(TransferFixture, "Retrieve a deleted fill as an independent clip and validate placement before applying",
        "[daw][transfer]") {
    start();
    const auto point = tip();
    const auto copy = object({ { "type", "previewMidiTransfer" }, { "mode", "copy" }, { "clipId", "fill" },
            { "to", point }, { "eventIds", Array<var> { "b" } } });
    REQUIRE_FALSE((bool) session.dispatch(copy)["ok"]);
    REQUIRE(history().size() == 0);
    run(object({ { "type", "deleteClip" }, { "clipId", "fill" } }));
    const auto preview = run(copy);
    REQUIRE(preview["clipId"].toString() != "fill");
    REQUIRE(preview["sourceClipId"].toString() == "fill");
    REQUIRE((double) preview["startBeat"] == 4.);
    REQUIRE(preview["notes"].size() == 1);
    REQUIRE_FALSE(locate(session.project(), preview["clipId"]).isValid());
    run(apply(preview));
    const auto clip = locate(session.project(), preview["clipId"]);
    REQUIRE((int) clip["notes"][0]["pitch"] == 62);
    REQUIRE_FALSE(clip.hasProperty("patternId"));
    run(object({ { "type", "undo" } }));
    REQUIRE_FALSE(locate(session.project(), preview["clipId"]).isValid());
    REQUIRE_FALSE(locate(session.project(), "fill").isValid());
    run(object({ { "type", "undo" } }));
    REQUIRE(lane().size() == 2);
    run(object({ { "type", "addTrack" }, { "trackId", "second" } }));
    copy.getDynamicObject()->setProperty("targetTrackId", "second");
    copy.getDynamicObject()->setProperty("startBeat", 16.);
    const auto other = run(copy);
    run(apply(other));
    const auto placed = locate(session.project(), other["clipId"]);
    REQUIRE(placed.getParent()["id"].toString() == "second");
    REQUIRE((double) placed["startBeat"] == 16.);
    REQUIRE(lane().size() == 2);
}

TEST_CASE("A MIDI passage includes both directions of a boundary move and preserves full note lengths", "[daw][transfer]") {
    const var base = Array<var> { note("into", 60, 90, 2.), note("out", 65, 90, 5.), note("end", 66, 90, 8.),
            note("drop", 64, 90, 6.), note("before", 63, 90, 3.75) };
    const var source = Array<var> { note("into", 60, 90, 4.), note("out", 65, 90, 9.), note("end", 70, 90, 8.),
            note("add", 73, 90, 7.95), note("before", 67, 90, 3.75) };
    const auto request = object({ { "beats", Array<var> { 4, 8 } } });
    const auto proposal = MidiMerge::prepare(base, base, source, request);
    REQUIRE(proposal.accepted.size() == 4);
    REQUIRE(proposal.notes.size() == 5);
    REQUIRE((double) proposal.notes[0]["beat"] == 4.);
    REQUIRE((double) proposal.notes[1]["beat"] == 9.);
    REQUIRE((int) proposal.notes[2]["pitch"] == 66);
    REQUIRE((int) proposal.notes[3]["pitch"] == 63);
    REQUIRE((double) proposal.notes[4]["duration"] == .5);
    request.getDynamicObject()->setProperty("beats", Array<var> { 4, 4 });
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, base, source, request), String);
    request.getDynamicObject()->setProperty("beats", Array<var> { 0, 8 });
    request.getDynamicObject()->setProperty("eventIds", Array<var> { "drop" });
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, base, source, request), String);
}

TEST_CASE("A sparse fill in a long pattern leaves unrelated event objects shared", "[daw][transfer]") {
    Array<var> events;
    for (int i = 0; i < 16384; ++i) {
        events.add(note(String(i), 60 + i % 12, 90, i * .25));
    }
    const var base = events;
    for (int i : { 0, 8000, 8001, 16383 }) {
        events.set(i, note(String(i), 77, 90, i * .25));
    }
    const auto request = object({ { "beats", Array<var> { 2000., 2004. } } });
    const auto result = MidiMerge::prepare(base, base, events, request);
    REQUIRE(result.notes.size() == 16384);
    REQUIRE(result.accepted.size() == 2);
    REQUIRE((int) result.notes[8000]["pitch"] == 77);
    REQUIRE((int) result.notes[8001]["pitch"] == 77);
    int replaced = 0;
    for (int i = 0; i < result.notes.size(); ++i) {
        replaced += result.notes[i].getDynamicObject() != base[i].getDynamicObject();
    }
    REQUIRE(replaced == 2);
}

TEST_CASE_METHOD(TransferFixture, "A transfer cannot overwrite a variation advanced in a second session",
        "[daw][transfer]") {
    start();
    const auto from = tip();
    set(68, 100);
    const auto to = tip();
    run(object({ { "type", "undo" } }));
    const auto saved = pin("Start");
    auto preview = run(merge(from, to));
    const auto previous = session.revision();
    Session other(catalog, {}, folder.getFile());
    REQUIRE((bool) other.dispatch(object({ { "type", "openVersion" }, { "projectId", session.project()["projectId"] },
            { "revisionId", saved["revisionId"] } }))["ok"]);
    REQUIRE((bool) other.dispatch(object({ { "type", "setTempo" }, { "tempo", 97. } }))["ok"]);
    REQUIRE((bool) other.dispatch(object({ { "type", "createVersion" }, { "name", "Later" } }))["ok"]);
    const auto records = history();
    const auto rejected = session.dispatch(apply(preview));
    REQUIRE_FALSE((bool) rejected["ok"]);
    REQUIRE(rejected["message"].toString().contains("variation changed"));
    REQUIRE(session.revision() == previous);
    REQUIRE(JSONUtils::deepEqual(records, history()));
    REQUIRE((int) lane()[0]["pitch"] == 60);
    run(object({ { "type", "redo" } }));
    REQUIRE((int) lane()[0]["pitch"] == 68);
}

TEST_CASE_METHOD(TransferFixture, "An edit fork needs explicit endpoints when the displaced score is not its base",
        "[daw][transfer]") {
    start();
    const auto fork = tip();
    set(67, 100);
    run(object({ { "type", "createVariation" }, { "name", "Earlier" }, { "editId", fork["editId"] } }));
    set(60, 90);
    const auto source = pin("Old draft");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "previewMidiTransfer" }, { "clipId", "fill" },
            { "to", source } }))["ok"]);
    const auto proposal = run(merge(fork, source));
    REQUIRE(proposal["accepted"].size() == 1);
    run(apply(proposal));
    REQUIRE((int) lane()[0]["pitch"] == 67);
    REQUIRE((int) lane()[0]["velocity"] == 90);
}

template <typename T>
T& visibleChild(Component& parent, String text = {}) {
    for (auto* child : parent.getChildren()) {
        if (auto* item = dynamic_cast<T*>(child); item && item->isVisible()) {
            if (text.isEmpty()) {
                return *item;
            }
            if (auto* button = dynamic_cast<TextButton*>(item); button && button->getButtonText().startsWith(text)) {
                return *item;
            }
        }
    }
    FAIL("Missing control " << typeid(T).name() << " " << text.toStdString());
    throw String("Missing control");
}

NoteReview& reviewFromMenu(Workspace& window, const String& item) {
    window.setSize(1024, 740);
    window.setVisible(true);
    auto menu = window.fileMenu();
    PopupMenu::MenuItemIterator items(menu, true);
    while (items.next()) {
        if (items.getItem().text == "Compare notes") {
            PopupMenu::MenuItemIterator comparisons(*items.getItem().subMenu);
            while (comparisons.next()) {
                if (comparisons.getItem().text == item) {
                    comparisons.getItem().action();
                    return visibleChild<NoteReview>(window);
                }
            }
        }
        if (item == "Edit history" && items.getItem().text == item) {
            items.getItem().action();
            break;
        }
    }
    return visibleChild<NoteReview>(window);
}

void findNoteTarget(NoteReview& roll, const String& hint, bool check = false) {
    roll.createComponentSnapshot(roll.getLocalBounds());
    const auto time = Time::getCurrentTime();
    const auto bottom = roll.getHeight() - 30;
    for (int y = check ? bottom : 40; y < (check ? roll.getHeight() : bottom); ++y) {
        for (int x = 80; x < roll.getWidth(); x += 8) {
            const Point<float> point((float) x, (float) y);
            const MouseEvent event(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                    1.f, 0.f, 0.f, 0.f, 0.f, &roll, &roll, time, point, time, 1, false);
            roll.mouseMove(event);
            if (roll.getTooltip().startsWith(hint)) {
                roll.mouseDown(event);
                return;
            }
        }
    }
    FAIL("Missing note target " << hint.toStdString());
}

TEST_CASE_METHOD(TransferFixture, "Retrieve from the journal tip can audition, cancel and undo a partial change",
        "[daw][transfer][ui]") {
    start();
    set(65, 100, 70);
    TemporaryFile file(".txt");
    Workspace window(session, file.getFile());
    auto& panel = reviewFromMenu(window, "Edit history");
    const auto get = [&] {
        auto menu = visibleChild<EditHistory>(panel).actions();
        PopupMenu::MenuItemIterator items(menu);
        while (items.next()) {
            if (items.getItem().text == "Restore selected notes") {
                items.getItem().action();
                return;
            }
        }
        FAIL("Missing selective restore");
    };
    get();
    auto& transfer = visibleChild<MidiTransferView>(panel);
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE((int) locate(session.transportProject(), "fill")["notes"][0]["pitch"] == 60);
    REQUIRE((int) lane()[0]["pitch"] == 65);
    visibleChild<TextButton>(transfer, "None").onClick();
    REQUIRE((int) locate(session.transportProject(), "fill")["notes"][0]["pitch"] == 65);
    REQUIRE_FALSE(visibleChild<TextButton>(transfer, "Apply").isEnabled());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(panel.isVisible());
    REQUIRE_FALSE(transfer.isVisible());
    get();
    auto& next = visibleChild<MidiTransferView>(panel);
    visibleChild<TextButton>(next, "None").onClick();
    auto& roll = visibleChild<NoteReview>(next);
    findNoteTarget(roll, "Include change");
    visibleChild<TextButton>(next, "Apply").onClick();
    const bool first = (int) lane()[0]["pitch"] == 60;
    REQUIRE(first != ((int) lane()[1]["pitch"] == 62));
    run(object({ { "type", "undo" } }));
    REQUIRE((int) lane()[0]["pitch"] == 65);
    REQUIRE((int) lane()[1]["pitch"] == 70);
}

TEST_CASE_METHOD(TransferFixture, "Compare notes resolves a variation conflict and applies to the indicated linked clips",
        "[daw][transfer][ui]") {
    const bool light = GENERATE(false, true);
    run(object({ { "type", "addTrack" }, { "trackId", "drums" }, { "name", "Glass" } }));
    const auto pattern = [](int pitch, bool changed) {
        Array<var> notes;
        const int pitches[] { 60, 64, 67, 69, 62, 65, 67, 64, 60, 64, 67, 65, pitch, 62, 60, 64 };
        for (int i = 0; i < 16; ++i) {
            auto item = note(String(i), pitches[i] + (changed && i % 4 == 2 ? 2 : 0), 90, i * .5);
            item.getDynamicObject()->setProperty("duration", .42);
            notes.add(item);
        }
        return notes;
    };
    run(object({ { "type", "createClip" }, { "trackId", "drums" }, { "clipId", "fill" }, { "name", "Keys" },
            { "startBeat", 0 }, { "lengthBeats", 8 }, { "notes", pattern(67, false) } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "fill" }, { "newId", "repeat" } }));
    pin("Start");
    run(object({ { "type", "createVariation" }, { "name", "Lift" } }));
    run(object({ { "type", "setNotes" }, { "clipId", "fill" }, { "notes", pattern(69, true) } }));
    pin("Lift keys");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    run(object({ { "type", "setNotes" }, { "clipId", "fill" }, { "notes", pattern(64, false) } }));
    TemporaryFile theme(".theme");
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    auto& panel = reviewFromMenu(window, "Lift");
    visibleChild<TextButton>(panel, "Retrieve").onClick();
    auto& transfer = visibleChild<MidiTransferView>(panel);
    auto& applyButton = visibleChild<TextButton>(transfer, "Apply");
    REQUIRE_FALSE(applyButton.isEnabled());
    REQUIRE(visibleChild<Label>(transfer).getTooltip().contains("Bars 1, 3"));
    const auto image = panel.createComponentSnapshot(panel.getLocalBounds());
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TRANSFER", {}); path.isNotEmpty()) {
        File file(path + (light ? "-mesa.png" : "-fold.png"));
        file.deleteFile();
        FileOutputStream out(file);
        REQUIRE(PNGImageFormat().writeImageToStream(image, out));
    }
    // The same conflict controls also open inside the history sidebar.
    transfer.setSize(432, 616);
    auto& keep = visibleChild<TextButton>(transfer, "Main");
    auto& take = visibleChild<TextButton>(transfer, "Lift");
    REQUIRE(keep.getRight() < take.getX());
    REQUIRE(take.getBottom() <= applyButton.getY());
    for (auto* button : { &keep, &take, &applyButton }) {
        REQUIRE(transfer.getComponentAt(button->getBounds().getCentre()) == button);
    }
    keep.onClick();
    REQUIRE(applyButton.isEnabled());
    visibleChild<TextButton>(transfer, "Reset").onClick();
    REQUIRE_FALSE(applyButton.isEnabled());
    visibleChild<TextButton>(transfer, "Lift").onClick();
    REQUIRE(applyButton.isEnabled());
    REQUIRE(window.keyPressed(KeyPress('3')));
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE((int) locate(session.transportProject(), "fill")["notes"][12]["pitch"] == 69);
    REQUIRE((int) lane()[12]["pitch"] == 64);
    applyButton.onClick();
    REQUIRE_FALSE(transfer.isVisible());
    REQUIRE((int) lane()[12]["pitch"] == 69);
    REQUIRE((int) lane("repeat")[2]["pitch"] == 69);
    run(object({ { "type", "undo" } }));
    REQUIRE((int) lane()[12]["pitch"] == 64);
    REQUIRE((int) lane("repeat")[2]["pitch"] == 67);
}

TEST_CASE_METHOD(TransferFixture, "Saved retrieval keeps a checked passage across pages and can recover a deleted clip",
        "[daw][transfer][ui]") {
    const bool deleted = GENERATE(false, true);
    run(object({ { "type", "addTrack" }, { "trackId", "drums" } }));
    run(object({ { "type", "createClip" }, { "trackId", "drums" }, { "clipId", "fill" },
            { "lengthBeats", 68 }, { "startBeat", 0 },
            { "notes", Array<var> { note("a", 60), note("b", 63, 90, 64.) } } }));
    pin("Long pattern");
    if (deleted) {
        run(object({ { "type", "deleteClip" }, { "clipId", "fill" } }));
    } else {
        run(object({ { "type", "setNotes" }, { "clipId", "fill" },
                { "notes", Array<var> { note("a", 61), note("b", 66, 90, 64.) } } }));
    }
    TemporaryFile file(".txt");
    Workspace window(session, file.getFile());
    auto& panel = reviewFromMenu(window, "Long pattern");
    visibleChild<TextButton>(panel, "Retrieve").onClick();
    auto& transfer = visibleChild<MidiTransferView>(panel);
    visibleChild<TextButton>(transfer, "None").onClick();
    REQUIRE(window.keyPressed(KeyPress(']')));
    findNoteTarget(visibleChild<NoteReview>(transfer), "Include change", true);
    REQUIRE(window.keyPressed(KeyPress('[')));
    auto& commit = visibleChild<TextButton>(transfer, "Apply");
    REQUIRE(commit.isEnabled());
    commit.onClick();
    const auto revisions = history();
    const auto receipt = revisions[revisions.size() - 1]["midiTransfer"];
    REQUIRE(receipt["mode"].toString() == (deleted ? "copy" : "restore"));
    const auto notes = lane(receipt["clipId"]);
    REQUIRE(notes.size() == (deleted ? 1 : 2));
    REQUIRE((int) notes[notes.size() - 1]["pitch"] == 63);
    if (deleted) {
        REQUIRE_FALSE(locate(session.project(), "fill").isValid());
    } else {
        REQUIRE((int) notes[0]["pitch"] == 61);
    }
}

TEST_CASE_METHOD(TransferFixture, "Result shows the local pitch after accepting a move to a distant passage",
        "[daw][transfer][ui]") {
    run(object({ { "type", "addTrack" }, { "trackId", "drums" } }));
    run(object({ { "type", "createClip" }, { "trackId", "drums" }, { "clipId", "fill" },
            { "lengthBeats", 68 }, { "startBeat", 0 }, { "notes", Array<var> { note("a", 60) } } }));
    pin("Original");
    run(object({ { "type", "createVariation" }, { "name", "Move" } }));
    run(object({ { "type", "setNotes" }, { "clipId", "fill" },
            { "notes", Array<var> { note("a", 45, 100, 64.) } } }));
    pin("Moved");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    run(object({ { "type", "setNotes" }, { "clipId", "fill" }, { "notes", Array<var> { note("a", 90) } } }));
    TemporaryFile file(".txt");
    Workspace window(session, file.getFile());
    auto& panel = reviewFromMenu(window, "Move");
    visibleChild<TextButton>(panel, "Retrieve").onClick();
    auto& transfer = visibleChild<MidiTransferView>(panel);
    auto& roll = visibleChild<NoteReview>(transfer);
    findNoteTarget(roll, "Choose Main");
    REQUIRE(window.keyPressed(KeyPress('3')));
    REQUIRE(window.keyPressed(KeyPress(']')));
    findNoteTarget(roll, MidiMessage::getMidiNoteName(90, true, true, 3));
    visibleChild<TextButton>(transfer, "Apply").onClick();
    REQUIRE((int) lane()[0]["pitch"] == 90);
    REQUIRE((double) lane()[0]["beat"] == 64.);
}

}
