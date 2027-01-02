#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Commands/Session.h"
#include "Project/History.h"
#include "Project/JournalFile.h"
#include "Project/NoteComparison.h"
#include "UI/Workspace.h"
#include "UI/NoteReview.h"

namespace {

using namespace juce;
using namespace Daw;

void chooseHistoryAction(EditHistory& history, const String& label) {
    auto menu = history.actions();
    PopupMenu::MenuItemIterator items(menu);
    while (items.next()) {
        if (items.getItem().text == label) {
            items.getItem().action();
            return;
        }
    }
    FAIL("Missing history action " << label);
}

struct HistoryFixture {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache { ".xml" };
    TemporaryFile library;
    TemporaryFile file { ".amr" };
    Catalog catalog { cache.getFile() };
    Session session { catalog, {}, library.getFile() };

    var run(const var& command) {
        const auto response = session.dispatch(command);
        INFO(response["message"].toString().toStdString());
        REQUIRE((bool) response["ok"]);
        return response["data"];
    }

    var inspect() {
        return run(object({ { "type", "inspectHistory" } }));
    }

    var edits() {
        return run(object({ { "type", "inspectEditHistory" } }));
    }

    var score(const var& id) {
        return run(object({ { "type", "inspectEditScore" }, { "editId", id } }));
    }

    bool writing() {
        return (bool) session.dispatch(object({ { "type", "inspectSession" } }))["data"]["automaticRecovery"]["writing"];
    }

    String finishRecovery(uint32 now) {
        String error;
        for (int i = 0; writing() && i < 1000; ++i) {
            Thread::sleep(2);
            error = session.pollRecovery(now, false);
        }
        REQUIRE_FALSE(writing());
        return error;
    }

    void tempo(double value) {
        run(object({ { "type", "setTempo" }, { "tempo", value } }));
    }
};

TEST_CASE_METHOD(HistoryFixture, "History restores native connections without requesting plug-in state",
        "[daw][history][connections]") {
    for (auto id : { "bass", "drums" }) {
        run(object({ { "type", "addTrack" }, { "trackId", id } }));
    }
    run(object({ { "type", "addConnection" }, { "connection", "duck" }, { "trackId", "bass" },
            { "slotId", "link" }, { "peerId", "drums" }, { "amount", 12. } }));
    const auto id = edits()["entries"].getArray()->getLast()["id"];
    run(object({ { "type", "removeEffect" }, { "trackId", "bass" }, { "slotId", "link" } }));
    session.auditionHistory(object({ { "editId", id } }), [](String error) { REQUIRE(error.isEmpty()); });
    REQUIRE(locate(session.transportProject(), "link")["peerId"].toString() == "drums");
    REQUIRE_FALSE(locate(session.project(), "link").isValid());
    session.endHistoryAudition();
    run(object({ { "type", "createVariation" }, { "editId", id }, { "name", "Ducked" } }));
    REQUIRE((double) locate(session.project(), "link")["amount"] == 12.);
}

TEST_CASE_METHOD(HistoryFixture, "Listening to a saved version preserves the live document and undo",
        "[daw][history][audition]") {
    tempo(60.);
    const auto saved = run(object({ { "type", "createVersion" }, { "name", "Slow" } }));
    tempo(150.);
    run(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    const auto document = JSON::toString(describe(session.project()));
    const auto log = edits();
    const auto revision = session.revision();
    const auto point = object({ { "revisionId", saved["revisionId"] } });
    session.audio().seek(2., true);
    session.auditionHistory(point, [](String error) { REQUIRE(error.isEmpty()); });
    AudioBuffer<float> block(2, 480);
    static_cast<AudioSource&>(session).getNextAudioBlock({ &block, 0, 480 });
    REQUIRE(std::abs(session.audibleBeat() - 2.01) < 1.e-8);
    run(object({ { "type", "stop" } }));
    REQUIRE_FALSE(session.playRequested());
    REQUIRE_FALSE((bool) run(object({ { "type", "inspectSession" } }))["playing"]);
    run(object({ { "type", "seek" }, { "beat", 7. } }));
    REQUIRE((double) run(object({ { "type", "inspectProject" } }))["beat"] == 7.);
    session.endHistoryAudition();
    REQUIRE_FALSE(session.audio().playing.load());
    REQUIRE(session.audibleBeat() == 7.);
    REQUIRE_FALSE(session.dirty());
    REQUIRE(session.revision() == revision);
    REQUIRE(JSONUtils::deepEqual(log, edits()));
    REQUIRE(JSON::toString(describe(session.project())) == document);
    session.auditionHistory(point, [](String error) { REQUIRE(error.isEmpty()); });
    run(object({ { "type", "undo" } }));
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE((double) session.project()["tempo"] == 60.);
}

TEST_CASE_METHOD(HistoryFixture, "The edit journal preserves both paths through undo without moving the cursor",
        "[daw][history][journal]") {
    const auto initial = edits();
    REQUIRE(initial["entries"].size() == 0);
    REQUIRE(JSON::toString(score(initial["baseId"])) == JSON::toString(describe(session.project())));
    run(object({ { "type", "batch" }, { "commands", Array<var> {
        object({ { "type", "addTrack" }, { "trackId", "keys" } }),
        object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
                { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> {
                    object({ { "beat", 1 }, { "duration", .5 }, { "pitch", 62 } }) } } }),
        object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } })
    } } }));
    const auto afterBatch = edits()["entries"];
    REQUIRE(afterBatch.size() == 1);
    REQUIRE(afterBatch[0]["operation"].toString() == "batch");
    REQUIRE(afterBatch[0]["beforeId"] == initial["baseId"]);
    const auto original = afterBatch[0]["id"];
    const auto before = JSON::toString(describe(session.project()));
    REQUIRE(JSON::toString(score(original)) == before);

    const auto change = [&](int pitch) {
        run(object({ { "type", "editNotes" }, { "clipId", "b" }, { "edits", Array<var> {
            object({ { "index", 0 }, { "pitch", pitch } }) } } }));
    };
    change(67);
    const auto first = JSON::toString(describe(session.project()));
    run(object({ { "type", "undo" } }));
    const auto undone = edits()["entries"];
    REQUIRE(undone.size() == 3);
    REQUIRE(undone[2]["operation"].toString() == "undo");
    REQUIRE(JSON::toString(score(undone[2]["id"])) == before);
    run(object({ { "type", "redo" } }));
    run(object({ { "type", "undo" } }));
    change(71);
    const auto log = edits()["entries"];
    REQUIRE(log.size() == 6);
    REQUIRE(log[3]["operation"].toString() == "redo");
    REQUIRE(JSON::toString(score(log[3]["id"])) == first);
    REQUIRE(log[5]["beforeId"] == log[4]["id"]);
    REQUIRE(log[5]["abandonedId"] == log[3]["id"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "redo" } }))["ok"]);
    const auto revision = session.revision();
    const auto selected = session.selection();
    const auto current = JSON::toString(describe(session.project()));
    auto previous = score(log[1]["id"]);
    REQUIRE(JSON::toString(previous) == first);
    previous["children"][1]["children"][0]["notes"][0].getDynamicObject()->setProperty("pitch", 12);
    REQUIRE(JSON::toString(score(log[1]["id"])) == first);
    REQUIRE(JSON::toString(score(original)) == before);
    REQUIRE(JSON::toString(score(log[5]["id"])) == current);
    const auto diff = run(object({ { "type", "inspectEditNotes" },
            { "fromId", log[1]["id"] }, { "toId", log[5]["id"] } }));
    REQUIRE(diff.size() == 1);
    REQUIRE((int) diff[0]["modified"] == 1);
    REQUIRE(diff[0]["placements"].size() == 2);
    REQUIRE(session.revision() == revision);
    REQUIRE(session.selection() == selected);
    REQUIRE(JSON::toString(describe(session.project())) == current);
    REQUIRE_FALSE(library.getFile().exists());
    run(object({ { "type", "undo" } }));
    REQUIRE(JSON::toString(describe(session.project())) == before);
}

TEST_CASE_METHOD(HistoryFixture, "Rejected transactions and non-edits leave the journal intact", "[daw][history][journal]") {
    tempo(90);
    const auto first = edits();
    tempo(90);
    run(object({ { "type", "seek" }, { "beat", 4. } }));
    run(object({ { "type", "selectClip" }, { "clipId", "" } }));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "batch" }, { "commands", Array<var> {
        object({ { "type", "addTrack" }, { "trackId", "rejected" } }),
        object({ { "type", "setTempo" }, { "tempo", -1. } })
    } } }))["ok"]);
    REQUIRE_FALSE(find(session.project(), "rejected").isValid());
    run(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    run(object({ { "type", "createVersion" }, { "name", "Pinned" } }));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "switchVariation" }, { "name", "Unknown" } }))["ok"]);
    REQUIRE(JSON::toString(edits()) == JSON::toString(first));
    const auto old = first["entries"][0]["id"];
    REQUIRE((double) score(old)["tempo"] == 90.);
    REQUIRE(session.audio().position.load() == 4.);
    REQUIRE_FALSE(session.dirty());

    run(object({ { "type", "createVariation" }, { "name", "Second" } }));
    REQUIRE(edits()["entries"].size() == 0);
    REQUIRE(edits()["variation"].toString() == "Second");
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "inspectEditScore" }, { "editId", old } }))["ok"]);
    tempo(117);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE(edits()["entries"].size() == 1);
    REQUIRE(edits()["entries"][0]["id"] == old);
    REQUIRE((double) score(old)["tempo"] == 90.);
    tempo(100);
    run(object({ { "type", "openProject" }, { "path", file.getFile().getFullPathName() } }));
    const auto reopened = edits()["entries"];
    REQUIRE(reopened[0]["id"] == old);
    const auto resumed = reopened[reopened.size() - 1];
    REQUIRE(resumed["operation"].toString() == "resume");
    REQUIRE(JSONUtils::deepEqual(score(resumed["id"]), describe(session.project())));
}

TEST_CASE_METHOD(HistoryFixture, "Keyframes bound replay across neighbouring, reverse and distant reads",
        "[daw][history][journal]") {
    for (int i = 0; i < 270; ++i) {
        tempo(70 + i % 180);
    }
    const auto log = edits();
    const auto& list = log["entries"];
    REQUIRE(list.size() == 270);
    for (int i = 0; i < list.size(); ++i) {
        REQUIRE((bool) list[i]["keyframe"] == ((i + 1) % 32 == 0));
    }
    for (int i : { 31, 32, 33, 30, 269, 63, 62, 0, 268 }) {
        REQUIRE((double) score(list[i]["id"])["tempo"] == 70 + i % 180);
    }
    REQUIRE((double) score(log["baseId"])["tempo"] == 120.);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "inspectEditNotes" },
            { "fromId", "expired" }, { "toId", log["baseId"] } }))["ok"]);
}

TEST_CASE("Inactive months do not consume editing days and older days keep their last score",
        "[daw][history][journal]") {
    auto root = newProject();
    EditJournal journal(root);
    const auto start = Time::fromISO8601("2026-01-01T12:00:00Z");
    for (int day = 0; day <= 30; ++day) {
        for (int i : { 0, 1 }) {
            EditJournal::Transaction transaction(root);
            root.setProperty("tempo", 70 + 2 * day + i, nullptr);
            transaction.commit(journal, "setTempo", start + RelativeTime::days(day * 3));
        }
        if (day == 29) {
            REQUIRE(journal.inspect()["entries"].size() == 60);
        }
    }
    const auto list = journal.inspect()["entries"];
    REQUIRE(list.size() == 61);
    REQUIRE(list[0]["operation"].toString() == "dayCheckpoint");
    REQUIRE((double) journal.score(list[0]["id"])["tempo"] == 71.);
    REQUIRE((double) journal.score(list[1]["id"])["tempo"] == 72.);
    REQUIRE((double) journal.score(list[60]["id"])["tempo"] == 131.);
}

TEST_CASE("Journal rollover replays ordering and excludes live media and processor state", "[daw][history][journal]") {
    auto root = newProject();
    Tree track("track", { { "id", "keys" }, { "name", "Piano" } });
    root.appendChild(track, nullptr);
    EditJournal journal(root, 1024);
    {
        EditJournal::Transaction transaction(root);
        track.setProperty("state", MemoryBlock(32, true), nullptr);
        track.setProperty("decodedAudio", "internal", nullptr);
        transaction.commit(journal, "capture");
    }
    REQUIRE(journal.inspect()["entries"].size() == 0);
    {
        EditJournal::Transaction transaction(root);
        track.appendChild(Tree("effect", { { "id", "a" }, { "state", MemoryBlock(8, true) } }), nullptr);
        track.appendChild(Tree("effect", { { "id", "b" } }), nullptr);
        track.moveChild(0, 1, nullptr);
        track.getChild(1).setProperty("name", "Delay", nullptr);
        track.removeProperty("name", nullptr);
        transaction.commit(journal, "routing");
    }
    const auto first = journal.inspect()["entries"][0]["id"];
    const auto arranged = JSON::toString(describe(root));
    REQUIRE(JSON::toString(journal.score(first)) == arranged);
    {
        EditJournal::Transaction transaction(root);
        track.setProperty("name", String::repeatedString("a", 2048), nullptr);
        transaction.commit(journal, "renameTrack");
    }
    const auto log = journal.inspect();
    REQUIRE(log["entries"].size() == 1);
    REQUIRE(log["baseId"] == first);
    REQUIRE(JSON::toString(journal.score(first)) == arranged);
    const auto latest = journal.score(log["entries"][0]["id"])["children"][1];
    REQUIRE(latest["name"] == track["name"]);
    REQUIRE(JSON::toString(latest["children"]) == JSON::toString(describe(track)["children"]));
}

TEST_CASE_METHOD(HistoryFixture, "An ordinary archive carries no private edits but the journal follows its ID",
        "[daw][history][journal]") {
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
            { "lengthBeats", 4 }, { "startBeat", 0 }, { "notes", Array<var> {
                object({ { "beat", 1 }, { "duration", .5 }, { "pitch", 62 } }) } } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    for (int i = 0; i < 31; ++i) {
        run(object({ { "type", "editNotes" }, { "clipId", "a" }, { "edits", Array<var> {
            object({ { "index", 0 }, { "pitch", 63 + i } }) } } }));
    }
    const auto saved = edits();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    REQUIRE(ZipFile(file.getFile()).getNumEntries() == 1);
    TemporaryFile renamed(".amr");
    REQUIRE(file.getFile().moveFileTo(renamed.getFile()));
    const auto open = object({ { "type", "openProject" }, { "path", renamed.getFile().getFullPathName() } });
    Session elsewhere(catalog, {}, cache.getFile().getSiblingFile(Uuid().toString()));
    REQUIRE((bool) elsewhere.dispatch(open)["ok"]);
    REQUIRE(elsewhere.dispatch(object({ { "type", "inspectEditHistory" } }))["data"]["entries"].size() == 0);
    Session reopened(catalog, {}, library.getFile());
    REQUIRE((bool) reopened.dispatch(open)["ok"]);
    const auto log = reopened.dispatch(object({ { "type", "inspectEditHistory" } }))["data"];
    REQUIRE(JSONUtils::deepEqual(saved, log));
    REQUIRE((bool) log["entries"][31]["keyframe"]);
    const auto diff = reopened.dispatch(object({ { "type", "inspectEditNotes" },
            { "fromId", log["entries"][2]["id"] }, { "toId", log["entries"][33]["id"] } }));
    REQUIRE((bool) diff["ok"]);
    REQUIRE((int) diff["data"][0]["modified"] == 1);
    REQUIRE(diff["data"][0]["placements"].size() == 2);
    REQUIRE_FALSE(reopened.dirty());
    REQUIRE(reopened.nextEdit(true) == "Edit notes - Track");
    REQUIRE((bool) reopened.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE((int) locate(reopened.project(), "a")["notes"][0]["pitch"] == 92);
    REQUIRE((int) locate(reopened.project(), "b")["notes"][0]["pitch"] == 92);
    REQUIRE((bool) reopened.dispatch(object({ { "type", "redo" } }))["ok"]);
    REQUIRE((int) locate(reopened.project(), "a")["notes"][0]["pitch"] == 93);
}

TEST_CASE_METHOD(HistoryFixture, "The history cursor follows edits through undo, redo and a fork",
        "[daw][history][tree]") {
    const auto timeline = [&] {
        return HistoryTimeline(run(object({ { "type", "inspectEditHistory" }, { "review", true } })), inspect());
    };
    const auto undo = object({ { "type", "undo" } });
    const auto redo = object({ { "type", "redo" } });
    tempo(90.);
    run(object({ { "type", "setPitchOffset" }, { "pitchOffset", 3 } }));
    tempo(110.);
    const auto original = timeline();
    REQUIRE(original.points.size() == 4);
    EditHistory panel(fold, original, [&](var request) { return run(request); }, [](const var&, const var&) {});
    panel.setSize(500, 828);
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            FileOutputStream out(File(path.replace(".png", "-cursor-" + suffix + ".png")));
            REQUIRE(PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()), out));
        }
    };
    const auto check = [&](int index) {
        auto view = timeline();
        REQUIRE(view.points.size() == original.points.size());
        REQUIRE(view.current == index);
        REQUIRE(view.lanes == 1);
        for (size_t i = 0; i < view.points.size(); ++i) {
            REQUIRE(view.points[i].id == original.points[i].id);
            REQUIRE(view.points[i].icon == original.points[i].icon);
        }
        panel.refresh(std::move(view));
        REQUIRE(panel.target(false).current);
        REQUIRE(panel.target(false).point.id == original.points[index].id);
        REQUIRE(JSONUtils::deepEqual(panel.target(false).score, describe(session.project())));
    };
    capture("before");
    run(undo);
    check(2);
    capture("undo");
    run(undo);
    check(1);
    run(undo);
    check(0);
    run(redo);
    check(1);
    run(redo);
    check(2);
    run(redo);
    check(3);
    run(undo);
    run(undo);
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    run(object({ { "type", "openProject" }, { "path", path } }));
    check(1);
    run(redo);
    check(2);
    run(undo);
    tempo(97.);
    const auto fork = timeline();
    REQUIRE(fork.points.size() == 5);
    REQUIRE(fork.current == 4);
    REQUIRE(fork.points[4].parent == 1);
    REQUIRE(fork.points[4].before == 1);
    REQUIRE(fork.points[2].lane == fork.points[3].lane);
    REQUIRE(fork.points[2].lane != fork.points[4].lane);
    REQUIRE(fork.points[3].retainedLabel.isNotEmpty());
    panel.refresh(fork);
    REQUIRE(panel.target(true).point.id == original.points[1].id);
    capture("fork");
    REQUIRE(session.nextEdit(false).isEmpty());
    run(undo);
    REQUIRE(timeline().current == 1);
    run(redo);
    REQUIRE(timeline().current == 4);
}

TEST_CASE_METHOD(HistoryFixture, "Auditing either side of a fork keeps the edit selected during project travel",
        "[daw][history][ui][tree]") {
    run(object({ { "type", "addTrack" }, { "trackId", "lead" }, { "name", "PWM Lead" } }));
    const auto gain = [&](double value) {
        run(object({ { "type", "setTrackGain" }, { "trackId", "lead" }, { "gain", value } }));
    };
    tempo(124);
    gain(-2.5);
    gain(-1.);
    run(object({ { "type", "setPan" }, { "trackId", "lead" }, { "pan", .3 } }));
    run(object({ { "type", "undo" } }));
    run(object({ { "type", "undo" } }));
    gain(-4.25);
    run(object({ { "type", "setSolo" }, { "trackId", "lead" }, { "solo", true } }));
    TemporaryFile theme(".theme");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setVisible(true);
    const auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(60); };
    flush();
    REQUIRE(window.keyPressed(KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    NoteReview* panel = nullptr;
    EditHistory* history = nullptr;
    for (auto* component : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(component)) {
            panel = review;
            for (auto* child : panel->getChildren()) {
                if (auto* browser = dynamic_cast<EditHistory*>(child)) {
                    history = browser;
                }
            }
        }
    }
    REQUIRE(history);
    const auto click = [&](const String& name) {
        for (auto* child : history->getChildren()) {
            if (auto* action = dynamic_cast<Button*>(child); action && action->getButtonText() == name) {
                REQUIRE(action->isShowing() == history->isShowing());
                REQUIRE(action->isEnabled());
                REQUIRE(panel->getComponentAt(action->getBounds().getCentre()) == action);
                action->onClick();
                flush();
                return;
            }
        }
        FAIL("Missing action " << name);
    };
    REQUIRE(history->target(false).point.edited == "On");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    const auto selected = history->target(false).point.id;
    const auto root = history->target(true).point.id;
    REQUIRE(history->target(false).point.original == "-2.5 dB");
    REQUIRE(history->target(false).point.edited == "-4.25 dB");
    const auto& gainPoint = history->target(false).point;
    REQUIRE(gainPoint.caption() == "Lower gain");
    REQUIRE(gainPoint.kind == "Track");
    REQUIRE(gainPoint.changeFrom(gainPoint) == String::fromUTF8("-2.5 → -4.25 dB"));
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
        REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path.replace(".png", "-audit.png") } })));
    }
    chooseHistoryAction(*history, "Other choice at this fork");
    REQUIRE(history->target(false).point.edited == "-1 dB");
    REQUIRE(history->target(true).point.id == root);
    REQUIRE((double) find(session.project(), "lead")["gain"] == -4.25);
    click("Current path");
    REQUIRE(history->target(false).current);
    click("All paths");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    click("Undo");
    REQUIRE(history->target(false).current);
    click("Undo");
    REQUIRE_FALSE(history->target(false).current);
    REQUIRE(history->target(false).point.id == selected);
    REQUIRE((double) find(session.project(), "lead")["gain"] == -2.5);
    click("Redo");
    click("Go to current");
    click("Redo");
    REQUIRE(history->target(false).current);
    REQUIRE(history->target(false).point.edited == "On");
}

TEST_CASE_METHOD(HistoryFixture, "Reopened undo meets live edits and restores saved redo", "[daw][history][journal]") {
    const auto path = file.getFile().getFullPathName();
    const auto save = object({ { "type", "saveProject" }, { "path", path } });
    const auto open = object({ { "type", "openProject" }, { "path", path } });
    const auto undo = object({ { "type", "undo" } });
    const auto redo = object({ { "type", "redo" } });
    run(object({ { "type", "addTrack" }, { "trackId", "lead" }, { "name", "Lead" } }));
    run(object({ { "type", "setTrackGain" }, { "trackId", "lead" }, { "gain", -4.25 } }));
    run(object({ { "type", "setSolo" }, { "trackId", "lead" }, { "solo", true } }));
    run(save);
    run(open);
    REQUIRE(session.nextEdit(true) == "Set solo - Lead");
    REQUIRE(run(undo)["action"].toString() == "Set solo - Lead");
    REQUIRE(run(redo)["action"].toString() == "Set solo - Lead");
    tempo(93.);
    run(undo);
    run(undo);
    REQUIRE_FALSE((bool) find(session.project(), "lead")["solo"]);
    run(undo);
    REQUIRE((double) find(session.project(), "lead")["gain"] == 0.);
    run(redo);
    REQUIRE((double) find(session.project(), "lead")["gain"] == -4.25);
    run(redo);
    REQUIRE((bool) find(session.project(), "lead")["solo"]);
    run(redo);
    REQUIRE((double) session.project()["tempo"] == 93.);
    run(undo);
    run(save);
    run(open);
    REQUIRE(session.nextEdit(false) == "Set tempo");
    run(redo);
    REQUIRE((double) session.project()["tempo"] == 93.);
    run(undo);
    tempo(101.);
    REQUIRE(session.nextEdit(false).isEmpty());
    REQUIRE_FALSE((bool) session.dispatch(redo)["ok"]);
}

TEST_CASE_METHOD(HistoryFixture, "Closing retains late edits but reopening starts from the saved score",
        "[daw][history][journal]") {
    const auto path = file.getFile().getFullPathName();
    const auto open = object({ { "type", "openProject" }, { "path", path } });
    tempo(88.);
    run(object({ { "type", "saveProject" }, { "path", path } }));
    var later;
    {
        Session other(catalog, {}, library.getFile());
        REQUIRE((bool) other.dispatch(open)["ok"]);
        REQUIRE((bool) other.dispatch(object({ { "type", "setTempo" }, { "tempo", 120. } }))["ok"]);
        later = other.dispatch(object({ { "type", "inspectEditHistory" } }))["data"]["entries"][1]["id"];
    }
    run(open);
    const auto log = edits()["entries"];
    REQUIRE(log.size() == 3);
    REQUIRE(log[2]["abandonedId"] == later);
    REQUIRE((double) score(later)["tempo"] == 120.);
    REQUIRE((double) score(log[2]["id"])["tempo"] == 88.);
    REQUIRE((double) session.project()["tempo"] == 88.);
    REQUIRE(session.nextEdit(true) == "Set tempo");
    tempo(111.);
    REQUIRE((double) score(edits()["entries"][3]["id"])["tempo"] == 111.);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) session.project()["tempo"] == 88.);
}

TEST_CASE_METHOD(HistoryFixture, "An abandoned edit can become a variation without losing the newer path",
        "[daw][history][journal]") {
    tempo(90);
    const auto pinned = run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    tempo(111);
    run(object({ { "type", "undo" } }));
    tempo(105);
    const auto log = edits()["entries"];
    const auto old = log[3]["abandonedId"];
    REQUIRE(old == log[1]["id"]);
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    run(object({ { "type", "openProject" }, { "path", path } }));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "createVariation" },
            { "name", "Bridge" }, { "editId", "gone" } }))["ok"]);
    REQUIRE(inspect()["revisions"].size() == 1);
    const auto result = run(object({ { "type", "createVariation" }, { "name", "Bridge" }, { "editId", old } }));
    REQUIRE((double) session.project()["tempo"] == 111.);
    REQUIRE(session.dirty());
    const auto records = inspect()["revisions"];
    REQUIRE(records.size() == 3);
    REQUIRE(records[0]["id"] == pinned["revisionId"]);
    REQUIRE(records[2]["parent"] == result["checkpoint"]);
    REQUIRE(records[2]["sourceEdit"] == old);
    REQUIRE(edits()["entries"].size() == 0);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE((double) session.project()["tempo"] == 105.);
    REQUIRE(JSONUtils::deepEqual(edits()["entries"], log));
    run(object({ { "type", "switchVariation" }, { "name", "Bridge" } }));
    REQUIRE((double) session.project()["tempo"] == 111.);
}

TEST_CASE_METHOD(HistoryFixture, "A variation from an edit requires consent to reuse matching processor bytes",
        "[daw][history][journal]") {
    auto project = newProject();
    find(project, "master").appendChild(Tree("effect", { { "id", "delay" }, { "plugin", "missing" },
            { "state", MemoryBlock("old", 3) } }), nullptr);
    REQUIRE(saveProject(project, file.getFile(), {}).wasOk());
    run(object({ { "type", "openProject" }, { "path", file.getFile().getFullPathName() } }));
    tempo(90);
    auto branch = object({ { "type", "createVariation" }, { "name", "Intro" }, { "editId", edits()["baseId"] } });
    REQUIRE_FALSE((bool) session.dispatch(branch)["ok"]);
    REQUIRE(inspect()["revisions"].size() == 0);
    REQUIRE((double) session.project()["tempo"] == 90.);
    auto restore = object({ { "type", "restoreVersion" }, { "editId", edits()["baseId"] } });
    REQUIRE_FALSE((bool) session.dispatch(restore)["ok"]);
    REQUIRE(inspect()["revisions"].size() == 0);
    REQUIRE((double) session.project()["tempo"] == 90.);
    branch.getDynamicObject()->setProperty("useCurrentPluginState", true);
    run(branch);
    REQUIRE((double) session.project()["tempo"] == 120.);
    REQUIRE(*locate(session.project(), "delay")["state"].getBinaryData() == MemoryBlock("old", 3));
}

TEST_CASE_METHOD(HistoryFixture, "An explicit export carries every variation and the unsaved score to a clean library",
        "[daw][history][journal]") {
    tempo(82);
    const auto main = edits();
    run(object({ { "type", "createVersion" }, { "name", "Intro" } }));
    run(object({ { "type", "createVariation" }, { "name", "Bridge" } }));
    tempo(98);
    session.pollRecovery(0, false);
    session.pollRecovery(15000, false);
    REQUIRE(finishRecovery(16000).isEmpty());
    tempo(110);
    const auto bridge = edits();
    const auto original = inspect();
    TemporaryFile destination;
    const auto command = object({ { "type", "exportHistory" }, { "path", destination.getFile().getFullPathName() } });
    run(command);
    REQUIRE_FALSE((bool) session.dispatch(command)["ok"]);
    REQUIRE(JSONUtils::deepEqual(original, inspect()));
    REQUIRE(session.dirty());
    const auto project = ProjectHistory::list(destination.getFile())["projects"][0];
    Session other(catalog, {}, destination.getFile());
    const auto open = object({ { "type", "openVersion" }, { "projectId", project["projectId"] },
            { "revisionId", project["revisionId"] } });
    REQUIRE((bool) other.dispatch(open)["ok"]);
    REQUIRE((double) other.project()["tempo"] == 110.);
    const auto get = object({ { "type", "inspectEditHistory" } });
    REQUIRE(JSONUtils::deepEqual(bridge, other.dispatch(get)["data"]));
    REQUIRE((bool) other.dispatch(object({ { "type", "switchVariation" }, { "name", "Main" } }))["ok"]);
    REQUIRE((double) other.project()["tempo"] == 82.);
    REQUIRE(JSONUtils::deepEqual(main, other.dispatch(get)["data"]));
    const auto automatic = original["revisions"][2];
    REQUIRE((bool) automatic["automatic"]);
    ProjectHistory libraryCopy(destination.getFile(), project["projectId"]);
    Tree recovered;
    REQUIRE(libraryCopy.recall(automatic, recovered).wasOk());
    REQUIRE((double) recovered["tempo"] == 98.);
    REQUIRE(JSONUtils::deepEqual(original, inspect()));
}

TEST_CASE_METHOD(HistoryFixture, "A failed export leaves no partial library or changes to the live score",
        "[daw][history][journal]") {
    tempo(85);
    run(object({ { "type", "createVariation" }, { "name", "Verse" } }));
    const auto local = JournalFile::path(library.getFile(), session.project()["projectId"], "Main");
    REQUIRE(local.replaceWithText("damaged"));
    tempo(105);
    TemporaryFile parent;
    REQUIRE(parent.getFile().createDirectory().wasOk());
    const auto path = parent.getFile().getChildFile("Export").getFullPathName();
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "exportHistory" }, { "path", path } }))["ok"]);
    REQUIRE(parent.getFile().getNumberOfChildFiles(File::findFilesAndDirectories) == 0);
    REQUIRE((double) session.project()["tempo"] == 105.);
    REQUIRE(local.loadFileAsString() == "damaged");
}

TEST_CASE_METHOD(HistoryFixture, "Stale and damaged journals cannot replace local history or block the project",
        "[daw][history][journal]") {
    const auto path = file.getFile().getFullPathName();
    const auto save = object({ { "type", "saveProject" }, { "path", path } });
    const auto open = object({ { "type", "openProject" }, { "path", path } });
    tempo(90.);
    run(save);
    const auto local = JournalFile::path(library.getFile(), session.project()["projectId"], "Main");
    Session other(catalog, {}, library.getFile());
    REQUIRE((bool) other.dispatch(open)["ok"]);
    tempo(91.);
    run(save);
    const auto good = local.loadFileAsString();
    REQUIRE((bool) other.dispatch(object({ { "type", "setTempo" }, { "tempo", 92. } }))["ok"]);
    REQUIRE((bool) other.dispatch(save)["ok"]);
    REQUIRE(other.dispatch(object({ { "type", "inspectEditHistory" } }))["data"]["error"].toString().isNotEmpty());
    REQUIRE(local.loadFileAsString() == good);
    REQUIRE(local.replaceWithText("damaged"));
    run(open);
    REQUIRE((double) session.project()["tempo"] == 92.);
    REQUIRE(edits()["error"].toString().isNotEmpty());
    tempo(120.);
    run(save);
    REQUIRE(local.loadFileAsString() == "damaged");
}

TEST_CASE_METHOD(HistoryFixture, "Versions survive reopening and a restore protects the edits it displaces", "[daw][history]") {
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    REQUIRE_FALSE(library.getFile().exists());
    const auto pinned = run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    REQUIRE_FALSE(session.dirty());
    tempo(99);
    run(object({ { "type", "saveProject" }, { "path", path } }));
    run(object({ { "type", "newProject" } }));
    REQUIRE(inspect()["revisions"].size() == 0);
    run(object({ { "type", "openProject" }, { "path", path } }));
    REQUIRE(inspect()["revisions"][0]["name"].toString() == "Sketch");
    tempo(75);
    const auto restore = run(object({ { "type", "restoreVersion" }, { "revisionId", pinned["revisionId"] } }));
    REQUIRE((double) session.project()["tempo"] == 120.);
    REQUIRE(session.dirty());
    const auto records = inspect()["revisions"];
    REQUIRE(records.size() == 3);
    REQUIRE(records[2]["parent"] == restore["checkpoint"]);
    REQUIRE(records[2]["snapshot"] == records[0]["snapshot"]);
    REQUIRE(records[2]["source"] == pinned["revisionId"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    run(object({ { "type", "restoreVersion" }, { "revisionId", restore["checkpoint"] } }));
    REQUIRE((double) session.project()["tempo"] == 75.);
    Tree saved;
    REQUIRE(readProject(file.getFile(), saved).wasOk());
    REQUIRE((double) saved["tempo"] == 99.);
}

TEST_CASE_METHOD(HistoryFixture, "Variation switches preserve both working states without rewriting the source", "[daw][history]") {
    const auto lineage = session.project()["projectId"];
    run(object({ { "type", "createVariation" }, { "name", "Alternate" } }));
    const auto initial = inspect();
    REQUIRE(initial["active"].toString() == "Alternate");
    REQUIRE(initial["variations"].size() == 2);
    REQUIRE(initial["revisions"][0]["snapshot"] == initial["revisions"][1]["snapshot"]);
    REQUIRE(initial["revisions"][1]["parent"] == initial["revisions"][0]["id"]);
    tempo(90);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE((double) session.project()["tempo"] == 120.);
    tempo(105);
    run(object({ { "type", "switchVariation" }, { "name", "Alternate" } }));
    REQUIRE((double) session.project()["tempo"] == 90.);
    REQUIRE(session.project()["projectId"] == lineage);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE((double) session.project()["tempo"] == 105.);
    const auto before = JSON::toString(inspect());
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "createVariation" }, { "name", "Alternate" } }))["ok"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "switchVariation" }, { "name", "Missing" } }))["ok"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "restoreVersion" }, { "revisionId", "../bad" } }))["ok"]);
    REQUIRE(JSON::toString(inspect()) == before);
    REQUIRE((double) session.project()["tempo"] == 105.);
}

TEST_CASE_METHOD(HistoryFixture, "Recovery follows the active variation and unchanged switches add no revisions", "[daw][history]") {
    run(object({ { "type", "createVariation" }, { "name", "Alternate" } }));
    tempo(92);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    tempo(110);
    const auto alternate = run(object({ { "type", "switchVariation" }, { "name", "Alternate" } }));
    const auto count = inspect()["revisions"].size();
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    run(object({ { "type", "switchVariation" }, { "name", "Alternate" } }));
    REQUIRE(inspect()["revisions"].size() == count);
    run(object({ { "type", "newProject" } }));
    const auto last = run(object({ { "type", "listHistories" } }))["projects"][0];
    REQUIRE(last["revisionId"] == alternate["revisionId"]);
    run(object({ { "type", "openVersion" }, { "projectId", last["projectId"] }, { "revisionId", last["revisionId"] } }));
    REQUIRE((double) session.project()["tempo"] == 92.);
    REQUIRE(inspect()["active"].toString() == "Alternate");
}

TEST_CASE_METHOD(HistoryFixture, "Desktop recovery waits for idle editing and snapshots a live unsaved song", "[daw][history]") {
    session.pollRecovery(100000, false);
    REQUIRE_FALSE(library.getFile().exists());
    tempo(92);
    session.pollRecovery(101000, false);
    tempo(98);
    session.pollRecovery(110000, false);
    session.pollRecovery(124999, false);
    REQUIRE_FALSE(writing());
    session.pollRecovery(125000, true);
    session.pollRecovery(139999, false);
    REQUIRE_FALSE(writing());
    session.audio().playing = true;
    session.pollRecovery(140000, false);
    REQUIRE_FALSE(writing());
    session.audio().playing = false;
    const int before = session.revision();
    session.pollRecovery(141000, false);
    REQUIRE(writing());
    REQUIRE(session.revision() == before);
    REQUIRE(session.dirty());
    tempo(115);
    REQUIRE(finishRecovery(142000).isEmpty());
    REQUIRE((double) session.project()["tempo"] == 115.);
    const auto protectedState = inspect();
    REQUIRE(protectedState["revisions"].size() == 1);
    REQUIRE(protectedState["variations"].size() == 0);
    const auto point = protectedState["revisions"][0];
    REQUIRE((double) run(object({ { "type", "inspectScore" }, { "revisionId", point["id"] } }))["tempo"] == 98.);
    session.pollRecovery(200999, false);
    REQUIRE_FALSE(writing());
    session.pollRecovery(201000, false);
    REQUIRE(writing());
    REQUIRE(finishRecovery(202000).isEmpty());
    REQUIRE(inspect()["revisions"].size() == 2);
    session.pollRecovery(301000, false);
    REQUIRE_FALSE(writing());
    run(object({ { "type", "undo" } }));
    REQUIRE((double) session.project()["tempo"] == 98.);
    run(object({ { "type", "newProject" } }));
    auto last = run(object({ { "type", "listHistories" } }))["projects"][0];
    run(object({ { "type", "openVersion" }, { "projectId", last["projectId"] }, { "revisionId", last["revisionId"] } }));
    REQUIRE((double) session.project()["tempo"] == 115.);
    session.pollRecovery(400000, false);
    REQUIRE_FALSE(writing());
}

TEST_CASE_METHOD(HistoryFixture, "Recovery retries failed writes without publishing a broken revision", "[daw][history]") {
    REQUIRE(library.getFile().replaceWithText("occupied"));
    tempo(83);
    session.pollRecovery(1000, false);
    session.pollRecovery(16000, false);
    REQUIRE(writing());
    REQUIRE(finishRecovery(17000).isNotEmpty());
    REQUIRE(library.getFile().loadFileAsString() == "occupied");
    REQUIRE(session.dirty());
    REQUIRE(library.getFile().deleteFile());
    session.pollRecovery(18000, false);
    REQUIRE_FALSE(writing());
    session.pollRecovery(76000, false);
    REQUIRE(writing());
    REQUIRE(finishRecovery(77000).isEmpty());
    REQUIRE(inspect()["revisions"].size() == 1);
}

TEST_CASE_METHOD(HistoryFixture, "Recovery distinguishes retained state from unavailable plug-ins without bytes",
        "[daw][history]") {
    auto track = find(session.project(), "master");
    auto retained = Tree("effect", { { "id", "delay" }, { "plugin", "missing" }, { "state", MemoryBlock("old", 3) } });
    auto missing = Tree("effect", { { "id", "reverb" }, { "plugin", "missing" } });
    track.appendChild(retained, nullptr);
    track.appendChild(missing, nullptr);
    tempo(105);
    session.pollRecovery(0, false);
    session.pollRecovery(15000, false);
    const auto error = finishRecovery(16000);
    INFO(error.toStdString());
    REQUIRE(error.isEmpty());
    const auto point = inspect()["revisions"][0];
    REQUIRE(point["retainedSlots"][0].toString() == "delay");
    REQUIRE(point["missingSlots"][0].toString() == "reverb");
    String failure;
    session.auditionHistory(object({ { "revisionId", point["id"] } }), [&](String error) { failure = error; });
    REQUIRE(failure.contains("missing plug-in state"));
    REQUIRE(&session.transport() == &session.audio());
    ProjectHistory reader(library.getFile(), session.project()["projectId"]);
    Tree project;
    REQUIRE(reader.recall(point, project).wasOk());
    REQUIRE(*locate(project, "delay")["state"].getBinaryData() == MemoryBlock("old", 3));
    REQUIRE_FALSE(locate(project, "reverb").hasProperty("state"));
}

TEST_CASE_METHOD(HistoryFixture, "A save or pinned version satisfies pending desktop recovery", "[daw][history]") {
    tempo(91);
    session.pollRecovery(500, false);
    run(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    session.pollRecovery(19500, false);
    REQUIRE_FALSE(writing());
    REQUIRE(inspect()["revisions"].size() == 0);
    tempo(102);
    session.pollRecovery(20000, false);
    run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    session.pollRecovery(40000, false);
    REQUIRE_FALSE(writing());
    REQUIRE(session.dirty());
    REQUIRE(inspect()["revisions"].size() == 1);
}

TEST_CASE_METHOD(HistoryFixture, "Automatic history rotates independently and preserves restored sources", "[daw][history]") {
    const auto named = run(object({ { "type", "createVersion" }, { "name", "Original" } }));
    const auto root = session.project();
    ProjectHistory writer(library.getFile(), root["projectId"]);
    const auto protect = [&] {
        REQUIRE(writer.refresh().wasOk());
        REQUIRE(writer.writeRecovery(RevisionStore::Capture(session.project(), {}), {}).wasOk());
    };
    tempo(91);
    protect();
    protect();
    auto state = inspect();
    REQUIRE(state["revisions"].size() == 2);
    REQUIRE(state["variations"][0]["head"] == named["revisionId"]);
    const auto first = state["revisions"][1];
    REQUIRE((bool) first["automatic"]);
    auto listed = run(object({ { "type", "listHistories" } }))["projects"][0];
    REQUIRE(listed["revisionId"] == first["id"]);
    tempo(130);
    const auto restore = run(object({ { "type", "restoreVersion" }, { "revisionId", first["id"] } }));
    REQUIRE((double) session.project()["tempo"] == 91.);
    for (int i = 0; i < ProjectHistory::automaticLimit + 3; ++i) {
        tempo(101 + i);
        protect();
    }
    const auto current = inspect();
    REQUIRE(current["variations"][0]["head"] == restore["revisionId"]);
    REQUIRE(current["revisions"].size() == ProjectHistory::automaticLimit + 4);
    const auto automatic = library.getFile().findChildFiles(File::findDirectories, true, "automatic");
    REQUIRE(automatic.size() == 1);
    REQUIRE(automatic[0].getNumberOfChildFiles(File::findFiles) == ProjectHistory::automaticLimit + 1);
    for (const auto& source : { first["id"], restore["revisionId"], named["revisionId"] }) {
        const auto score = run(object({ { "type", "inspectScore" }, { "revisionId", source } }));
        REQUIRE((double) score["tempo"] == (source == named["revisionId"] ? 120. : 91.));
    }
    run(object({ { "type", "restoreVersion" }, { "revisionId", restore["revisionId"] } }));
    REQUIRE((double) session.project()["tempo"] == 91.);
}

TEST_CASE_METHOD(HistoryFixture, "Recovery charges shared state once and keeps the newest oversized snapshot",
        "[daw][history]") {
    auto root = session.project();
    Tree slot("effect", { { "id", "fx" }, { "plugin", "missing" }, { "state", MemoryBlock(8192, true) } });
    find(root, "master").appendChild(slot, nullptr);
    ProjectHistory writer(library.getFile(), root["projectId"]);
    const auto protect = [&](int bpm, int64 budget) {
        tempo(bpm);
        REQUIRE(writer.refresh().wasOk());
        REQUIRE(writer.writeRecovery(RevisionStore::Capture(root, {}), { "fx" }, budget).wasOk());
    };
    protect(101, 12288);
    protect(102, 12288);
    REQUIRE(inspect()["revisions"].size() == 2);
    slot.setProperty("state", var(MemoryBlock(16384, true)), nullptr);
    protect(103, 12288);
    const auto history = inspect()["revisions"];
    REQUIRE(history.size() == 1);
    Tree recalled;
    REQUIRE(writer.recall(history[0], recalled).wasOk());
    REQUIRE((double) recalled["tempo"] == 103.);
    REQUIRE(locate(recalled, "fx")["state"].getBinaryData()->getSize() == 16384);
    const auto files = library.getFile().findChildFiles(File::findDirectories, true, "automatic");
    REQUIRE(files.size() == 1);
    REQUIRE(files[0].getNumberOfChildFiles(File::findFiles) == 2);
}

TEST_CASE_METHOD(HistoryFixture, "An older recovery job cannot replace a newer manual checkpoint", "[daw][history]") {
    const auto root = session.project();
    ProjectHistory writer(library.getFile(), root["projectId"]);
    REQUIRE(writer.refresh().wasOk());
    RevisionStore::Capture capture(root, {});
    tempo(95);
    const auto saved = run(object({ { "type", "createVersion" }, { "name", "New" } }));
    REQUIRE(writer.writeRecovery(capture, {}).failed());
    auto listed = run(object({ { "type", "listHistories" } }))["projects"][0];
    REQUIRE(listed["revisionId"] == saved["revisionId"]);
    REQUIRE(inspect()["revisions"].size() == 1);
}

TEST_CASE_METHOD(HistoryFixture, "An unreadable version cannot replace current work or consume undo", "[daw][history]") {
    auto pinned = run(object({ { "type", "createVersion" }, { "name", "Before" } }));
    auto snapshot = inspect()["revisions"][0]["snapshot"].toString();
    tempo(90);
    const auto files = library.getFile().findChildFiles(File::findFiles, true, snapshot);
    REQUIRE(files.size() == 1);
    REQUIRE(files[0].replaceWithText("broken"));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "restoreVersion" },
            { "revisionId", pinned["revisionId"] } }))["ok"]);
    REQUIRE((double) session.project()["tempo"] == 90.);
    REQUIRE(inspect()["revisions"].size() == 1);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) session.project()["tempo"] == 120.);
}

TEST_CASE_METHOD(HistoryFixture, "A stale writer cannot publish over another checkpoint", "[daw][history]") {
    const auto project = session.project();
    const String lineage = project["projectId"];
    ProjectHistory writer(library.getFile(), lineage);
    REQUIRE(writer.refresh().wasOk());
    var pending;
    REQUIRE(writer.checkpoint(project, {}, "Main", "Pending", pending).wasOk());
    auto committed = run(object({ { "type", "createVersion" }, { "name", "Published" } }));
    REQUIRE(writer.publish(pending, "Stale").failed());
    REQUIRE(inspect()["revisions"].size() == 1);
    REQUIRE(inspect()["revisions"][0]["id"] == committed["revisionId"]);
}

TEST_CASE_METHOD(HistoryFixture, "Local history can reopen an unsaved song without inheriting the active file", "[daw][history]") {
    run(object({ { "type", "renameProject" }, { "name", "Unfiled" } }));
    tempo(85);
    auto saved = run(object({ { "type", "createVersion" }, { "name", "Verse" } }));
    run(object({ { "type", "newProject" } }));
    File association;
    session.fileChanged = [&](const File& path) { association = path; };
    run(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    REQUIRE(association == file.getFile());
    auto list = run(object({ { "type", "listHistories" } }));
    REQUIRE(list["projects"].size() == 1);
    auto song = list["projects"][0];
    REQUIRE(song["name"].toString() == "Unfiled");
    REQUIRE(song["revisionId"] == saved["revisionId"]);
    run(object({ { "type", "openVersion" }, { "projectId", song["projectId"] }, { "revisionId", song["revisionId"] } }));
    REQUIRE(association == File());
    REQUIRE(session.dirty());
    REQUIRE((double) session.project()["tempo"] == 85.);
    REQUIRE(inspect()["revisions"].size() == 1);
    const auto index = library.getFile().findChildFiles(File::findFiles, true, "history");
    REQUIRE(index.size() == 1);
    REQUIRE(index[0].replaceWithText("truncated"));
    list = run(object({ { "type", "listHistories" } }));
    REQUIRE(list["projects"].size() == 0);
    REQUIRE((int) list["unavailable"] == 1);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "createVersion" }, { "name", "Later" } }))["ok"]);
    REQUIRE(index[0].loadFileAsString() == "truncated");
}

TEST_CASE_METHOD(HistoryFixture, "The variation selector and File menu follow the same project", "[daw][ui][history]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    const auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(50); };
    const auto choose = [&](const String& text) {
        auto menu = window.fileMenu();
        PopupMenu::MenuItemIterator items(menu, true);
        while (items.next()) {
            const auto& item = items.getItem();
            if (item.text.startsWith(text) && item.isEnabled && item.action) {
                item.action();
                flush();
                return;
            }
        }
        FAIL("Missing action " << text);
    };
    TextButton* selector = nullptr;
    for (auto* child : window.getChildren()) {
        if (child->getName() == "Variations and versions") {
            selector = dynamic_cast<TextButton*>(child);
        }
    }
    REQUIRE(selector);
    window.setSize(1392, 872);
    REQUIRE(selector->isVisible());
    REQUIRE(selector->getBounds().getCentreY() == 22);
    REQUIRE(selector->getButtonText().startsWith("Main"));
    REQUIRE(selector->getHeight() == 30);
    const auto prompt = [&](const String& action) {
        choose(action);
        auto* dialog = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
        REQUIRE(dialog);
        REQUIRE(dialog->findColour(AlertWindow::backgroundColourId) == Theme(light).surface);
        return dialog;
    };
    prompt("New variation...")->triggerButtonClick("Cancel");
    flush();
    REQUIRE(inspect()["revisions"].size() == 0);
    auto* dialog = prompt("Save version...");
    dialog->getTextEditor("name")->setText("Original");
    dialog->triggerButtonClick("Save");
    flush();
    REQUIRE(inspect()["revisions"].size() == 1);
    window.setSize(980, 660);
    REQUIRE_FALSE(selector->isVisible());
    dialog = prompt("New variation...");
    dialog->getTextEditor("name")->setText("Late drums");
    dialog->triggerButtonClick("Create");
    flush();
    REQUIRE(inspect()["active"].toString() == "Late drums");
    window.setSize(1392, 872);
    REQUIRE(selector->getButtonText().startsWith("Late drums"));
    tempo(105);
    choose("Main");
    REQUIRE((double) session.project()["tempo"] == 120.);
    REQUIRE(selector->getButtonText().startsWith("Main"));
    tempo(130);
    choose("Original");
    REQUIRE((double) session.project()["tempo"] == 120.);
}

TEST_CASE_METHOD(HistoryFixture, "Note review groups linked edits and skips unchanged bars", "[daw][history]") {
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    Array<var> notes;
    for (int i = 0; i < 96; ++i) {
        notes.add(object({ { "beat", i }, { "duration", .5 }, { "pitch", 62 } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 96 }, { "notes", notes } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    auto pinned = run(object({ { "type", "createVersion" }, { "name", "Original" } }));
    run(object({ { "type", "editNotes" }, { "clipId", "b" }, { "edits", Array<var> {
            object({ { "index", 9 }, { "velocity", 64 } }), object({ { "index", 87 }, { "pitch", 72 } }) } } }));
    const int revision = session.revision();
    auto score = run(object({ { "type", "inspectScore" }, { "revisionId", pinned["revisionId"] } }));
    auto review = NoteComparison::compare(describe(session.project()), score);
    REQUIRE(review.size() == 1);
    REQUIRE(review[0].placements.size() == 2);
    REQUIRE(review[0].patternBeat(105., true) == 9.);
    REQUIRE(review[0].patternBeat(192., false) == -1.);
    REQUIRE(review[0].modified == 2);
    REQUIRE(review[0].added == 0);
    REQUIRE(review[0].removed == 0);
    REQUIRE(review[0].bars == 24);
    REQUIRE(review[0].passages.size() == 2);
    REQUIRE(review[0].passages[0].changedBars == Range<int>(2, 3));
    const auto& marks = review[0].passages[0].marks;
    REQUIRE(std::count_if(marks.begin(), marks.end(), [](const auto& m) { return m.velocityChanged; }) == 2);
    REQUIRE(review[0].passages[0].firstBar == 1);
    REQUIRE(review[0].passages[1].lastBar == 22);
    REQUIRE(session.revision() == revision);
    run(object({ { "type", "undo" } }));
    REQUIRE(NoteComparison::compare(describe(session.project()), score).empty());
}

TEST_CASE_METHOD(HistoryFixture, "Short fills stay whole around a single edit", "[daw][history]") {
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
            { "startBeat", 40 }, { "lengthBeats", 16 }, { "notes", Array<var> {
                object({ { "beat", 0 }, { "duration", .5 }, { "pitch", 62 } }),
                object({ { "beat", 15 }, { "duration", .5 }, { "pitch", 64 } }) } } }));
    const auto before = describe(session.project());
    run(object({ { "type", "editNotes" }, { "clipId", "a" },
            { "edits", Array<var> { object({ { "index", 1 }, { "duration", .25 } }) } } }));
    const auto review = NoteComparison::compare(before, describe(session.project()));
    REQUIRE(review.size() == 1);
    REQUIRE(review[0].passages.size() == 1);
    const auto& page = review[0].passages.front();
    REQUIRE(page.firstBar == 0);
    REQUIRE(page.lastBar == 3);
    REQUIRE(page.changedBars == Range<int>(3, 4));
    REQUIRE(page.marks.size() == 3);
}

TEST_CASE_METHOD(HistoryFixture, "A dense chord is paged without omitting or repeating changed notes", "[daw][history]") {
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    const auto before = describe(session.project());
    Array<var> notes;
    for (int i = 0; i < 150; ++i) {
        notes.add(object({ { "beat", 0 }, { "duration", .25 }, { "pitch", 60 + i % 12 } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", notes } }));
    const auto after = describe(session.project());
    const auto review = NoteComparison::compare(before, after);
    REQUIRE(review.size() == 1);
    REQUIRE(review.front().added == 150);
    REQUIRE(review.front().passages.size() == 3);
    std::set<String> seen;
    for (const auto& page : review.front().passages) {
        REQUIRE(page.marks.size() <= 64);
        for (const auto& note : page.marks) {
            REQUIRE(seen.insert(note.id).second);
        }
    }
    REQUIRE(seen.size() == 150);
    REQUIRE(NoteComparison::compare(after, before).front().removed == 150);
}

TEST_CASE("Note review keeps silent semitones and darkens only accidental lanes in every view",
        "[daw][history][ui]") {
    ScopedJuceInitialiser_GUI gui;
    const bool light = GENERATE(false, true);
    const Theme palette(light);
    using Side = NoteComparison::Side;
    NoteComparison diff;
    diff.bars = 2;
    diff.passages.push_back({ 0, 0, {
        { 0., .5, 60, 90, Side::Current, "low" },
        { 1., .5, 64, 90, Side::Shared, "middle" },
        { 2., .5, 69, 90, Side::Incoming, "high" },
        { 2.5, .5, 69, 90, Side::Current, "shift" },
        { 2.75, .5, 69, 90, Side::Incoming, "shift" }
    }, { 0, 1 } });
    diff.passages.push_back({ 1, 1, {
        { 4., .5, 0, 90, Side::Shared, "bottom" },
        { 5., .5, 127, 90, Side::Incoming, "top" }
    }, { 1, 2 } });
    NoteReview review(palette, 0, "Main", "Sketch", { diff });
    review.setSize(1024, 378);
    // The first passage fits B through A# at the editor's maximum zoom.
    const auto y = [](int pitch) { return 102 + (70 - pitch) * 22 + 11; };
    const auto matches = [](Colour sample, Colour expected) {
        return std::abs(sample.getRed() - expected.getRed()) <= 2
                && std::abs(sample.getGreen() - expected.getGreen()) <= 2
                && std::abs(sample.getBlue() - expected.getBlue()) <= 2;
    };
    for (int view : { '1', '2', '3' }) {
        REQUIRE(review.keyPressed(KeyPress(view)));
        const auto image = review.createComponentSnapshot(review.getLocalBounds());
        const auto lane = [&](int pitch) { return image.getPixelAt(930, y(pitch)); };
        const auto key = [&](int pitch) { return image.getPixelAt(266, y(pitch)).getBrightness(); };
        REQUIRE(lane(61).getBrightness() < lane(60).getBrightness());
        for (int pitch = 59; pitch <= 70; ++pitch) {
            CAPTURE(pitch, view);
            const bool accidental = MidiMessage::isMidiNoteBlack(pitch);
            REQUIRE(lane(pitch) == lane(accidental ? 61 : 60));
            REQUIRE((key(pitch) < 0.5f) == (light ? accidental : !accidental));
        }
        const auto shared = lane(64).overlaidWith(palette.mutedText.withAlpha(.77f));
        REQUIRE(matches(image.getPixelAt(546, y(64)), shared));
        REQUIRE(matches(image.getPixelAt(546, y(64) - 8), shared));
        REQUIRE(image.getPixelAt(546, y(64) - 10).getPerceivedBrightness() < shared.getPerceivedBrightness());
        // The upper corner rounds away from the fill and the pitch name sits at the left.
        REQUIRE_FALSE(matches(image.getPixelAt(505, y(64) - 9), shared));
        bool labelled = false;
        for (int x = 508; x < 524; ++x) {
            labelled |= !matches(image.getPixelAt(x, y(64)), shared);
        }
        REQUIRE(labelled);
        if (view != '1') {
            // The first A touches the next note without overlapping it.
            const auto incoming = lane(69).overlaidWith(palette.master.withAlpha(.9f));
            REQUIRE(matches(image.getPixelAt(715, y(69) - 8), incoming));
            REQUIRE(matches(image.getPixelAt(715, y(69) + 8), incoming));
            REQUIRE(image.getPixelAt(715, y(69) - 10).getPerceivedBrightness() < incoming.getPerceivedBrightness());
            REQUIRE(matches(image.getPixelAt(840, y(69) + 6), incoming));
            if (view == '2') {
                const auto current = lane(69).overlaidWith(palette.periwinkle.withAlpha(.12f));
                REQUIRE_FALSE(matches(image.getPixelAt(820, y(69) - 10), current));
                REQUIRE(matches(image.getPixelAt(820, y(69) - 6), current));
            } else {
                REQUIRE(matches(image.getPixelAt(840, y(69) - 6), incoming));
            }
        }
    }

    REQUIRE(review.keyPressed(KeyPress(']')));
    review.setSize(1024, 626);
    const auto wide = review.createComponentSnapshot(review.getLocalBounds());
    REQUIRE(matches(wide.getPixelAt(546, 104), wide.getPixelAt(930, 104).overlaidWith(palette.master.withAlpha(.9f))));
    REQUIRE(matches(wide.getPixelAt(378, 612), wide.getPixelAt(930, 612).overlaidWith(palette.mutedText.withAlpha(.77f))));
}

TEST_CASE_METHOD(HistoryFixture, "The native note review keeps its view across passages and leaves the score live",
        "[daw][history][ui]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    const bool automatic = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "renameProject" }, { "name", "Low Orbit" } }));
    for (const auto& track : StringArray { "Keys", "Bass" }) {
        run(object({ { "type", "addTrack" }, { "trackId", track }, { "name", track } }));
        Array<var> notes;
        for (int i = 0; i < 96; ++i) {
            notes.add(object({ { "beat", i * .5 }, { "duration", .375 },
                    { "pitch", (track == "Keys" ? 60 : 36) + (i * 5 % 8) } }));
        }
        run(object({ { "type", "createClip" }, { "trackId", track }, { "clipId", track + "1" },
                { "name", track == "Keys" ? "Glass" : "Root" },
                { "startBeat", 0 }, { "lengthBeats", 48 }, { "notes", notes } }));
        run(object({ { "type", "duplicateClip" }, { "clipId", track + "1" }, { "newId", track + "2" } }));
    }
    String source = "New  Sketch";
    if (automatic) {
        session.pollRecovery(0, false);
        session.pollRecovery(15000, false);
        REQUIRE(finishRecovery(16000).isEmpty());
        source = "New  Main  Just now";
    } else {
        run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    }
    Array<var> clipEdits;
    for (const auto& track : StringArray { "Keys", "Bass" }) {
        const int root = track == "Keys" ? 60 : 36;
        clipEdits.add(object({ { "type", "editNotes" }, { "clipId", track + "1" }, { "edits", Array<var> {
                object({ { "index", 16 }, { "velocity", 43 } }), object({ { "index", 18 }, { "pitch", root + 6 } }),
                object({ { "index", 21 }, { "pitch", root + 8 } }), object({ { "index", 68 }, { "pitch", root + 12 } }) } } }));
    }
    run(object({ { "type", "batch" }, { "commands", clipEdits } }));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1392, 872);
    const auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(50); };
    flush();
    const auto open = [&] {
        auto menu = window.fileMenu();
        PopupMenu::MenuItemIterator items(menu, true);
        while (items.next()) {
            const auto& item = items.getItem();
            if (item.text == "Compare notes") {
                REQUIRE(item.subMenu);
                PopupMenu::MenuItemIterator choices(*item.subMenu);
                REQUIRE(choices.next());
                if (automatic) {
                    REQUIRE(choices.getItem().text == "Recovery points");
                    REQUIRE(choices.getItem().subMenu);
                    PopupMenu::MenuItemIterator points(*choices.getItem().subMenu);
                    REQUIRE(points.next());
                    REQUIRE(points.getItem().text == "Main");
                    REQUIRE(points.getItem().shortcutKeyDescription == "Auto, Just now");
                    points.getItem().action();
                } else {
                    REQUIRE(choices.getItem().text == "Sketch");
                    REQUIRE(choices.getItem().shortcutKeyDescription == "Main, Just now");
                    choices.getItem().action();
                }
                flush();
                break;
            }
        }
        for (auto* child : window.getChildren()) {
            if (auto* review = dynamic_cast<NoteReview*>(child)) {
                REQUIRE(review->isVisible());
                return review;
            }
        }
        FAIL("No comparison");
    };
    const int revision = session.revision();
    const auto selected = session.selection();
    Component::SafePointer<NoteReview> panel(open());
    if (const auto path = SystemStats::getEnvironmentVariable("STRATA_REVIEW", {}); path.isNotEmpty()) {
        const auto image = automatic ? path.replace(".png", "-auto.png") : path;
        REQUIRE((bool) run(object({ { "type", "screenshot" },
                { "path", light ? image.replace(".png", "-mesa.png") : image } })));
    }
    const auto button = [&](const String& label) {
        for (auto* child : panel->getChildren()) {
            if (auto* tab = dynamic_cast<TextButton*>(child); tab && tab->getButtonText() == label) {
                return tab;
            }
        }
        FAIL("Missing button " << label);
    };
    REQUIRE(button("Overlay")->getToggleState());
    REQUIRE(button("Main")->getRight() == button("Overlay")->getX());
    REQUIRE(button("Overlay")->getRight() == button(source)->getX());
    REQUIRE_FALSE(button("<")->isEnabled());
    REQUIRE(window.keyPressed(KeyPress('3')));
    REQUIRE(window.keyPressed(KeyPress(']')));
    REQUIRE_FALSE(button(">")->isEnabled());
    for (auto* child : panel->getChildren()) {
        if (auto* patterns = dynamic_cast<ListBox*>(child)) {
            patterns->selectRow(1);
        }
    }
    REQUIRE_FALSE(button("<")->isEnabled());
    REQUIRE(button(source)->getToggleState());
    window.setSize(980, 660);
    REQUIRE(panel->getWidth() == 980);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::deleteKey)));
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE_FALSE(panel->isVisible());
    REQUIRE(session.revision() == revision);
    REQUIRE(session.selection() == selected);
    const KeyPress historyKey('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0);
    REQUIRE(window.keyPressed(historyKey));
    ListBox* choices = nullptr;
    for (auto* component : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(component)) {
            for (auto* child : review->getChildren()) {
                if (auto* rows = dynamic_cast<ListBox*>(child)) {
                    choices = rows;
                }
            }
        }
    }
    REQUIRE(choices);
    REQUIRE(choices->isVisible());
    REQUIRE(choices->getModel()->getNumRows() == 2);
    choices->selectRow(1);
    REQUIRE(choices->getModel()->getTooltipForRow(1).contains("2 linked clips"));
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty() && !automatic) {
        path = path.replace(".png", light ? "-multi-mesa.png" : "-multi.png");
        REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
    }
    REQUIRE(window.keyPressed(historyKey));
    const auto edited = describe(session.project());
    run(object({ { "type", "undo" } }));
    REQUIRE(JSON::toString(describe(session.project())) != JSON::toString(edited));
    run(object({ { "type", "redo" } }));
    REQUIRE(JSON::toString(describe(session.project())) == JSON::toString(edited));
    panel = open();
    tempo(99);
    flush();
    REQUIRE_FALSE(panel);
}


TEST_CASE_METHOD(HistoryFixture, "History skips default resets, neutral batches and automatic backups",
        "[daw][history][tree][settings]") {
    run(object({ { "type", "addTrack" }, { "trackId", "bass" } }));
    const auto first = edits();
    run(object({ { "type", "setTrackGain" }, { "trackId", "bass" }, { "gain", 0. } }));
    run(object({ { "type", "setPan" }, { "trackId", "bass" }, { "pan", 0. } }));
    run(object({ { "type", "setMute" }, { "trackId", "bass" }, { "mute", false } }));
    REQUIRE(JSONUtils::deepEqual(first, edits()));
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setTrackGain" }, { "trackId", "bass" },
            { "gain", "bad" } }))["ok"]);
    run(object({ { "type", "batch" }, { "commands", Array<var> {
        object({ { "type", "setTrackGain" }, { "trackId", "bass" }, { "gain", -3. } }),
        object({ { "type", "setTrackGain" }, { "trackId", "bass" }, { "gain", 0. } })
    } } }));
    tempo(105);
    session.pollRecovery(0, false);
    session.pollRecovery(15000, false);
    REQUIRE(finishRecovery(16000).isEmpty());
    const auto versions = inspect();
    REQUIRE(versions["revisions"].size() == 1);
    REQUIRE((bool) versions["revisions"][0]["automatic"]);
    const auto log = edits();
    const auto review = run(object({ { "type", "inspectEditHistory" }, { "review", true } }));
    const HistoryTimeline timeline(review, versions);
    REQUIRE(timeline.points.size() == 3);
    const auto& tip = timeline.points[timeline.current];
    REQUIRE(tip.label == "Set tempo");
    REQUIRE(timeline.points[tip.before].id == first["entries"][0]["id"].toString());
    REQUIRE(JSONUtils::deepEqual(log, edits()));
    REQUIRE(JSONUtils::deepEqual(versions, inspect()));
}

TEST_CASE("Old journals retain reset IDs but omit them from browsing", "[daw][history][tree][settings]") {
    auto project = newProject();
    auto master = find(project, "master");
    EditJournal journal(project);
    for (int i = 0; i < 32; ++i) {
        EditJournal::Transaction transaction(project);
        if (i % 2) {
            master.removeProperty("gain", nullptr);
        } else {
            master.setProperty("gain", 0., nullptr);
        }
        transaction.commit(journal, "setTrackGain");
    }
    REQUIRE(journal.inspect()["entries"].size() == 32);
    REQUIRE(journal.score(journal.tip()).isObject());
    REQUIRE(HistoryTimeline(journal.inspect(true), {}).points.size() == 1);
}

TEST_CASE_METHOD(HistoryFixture, "History compares project controls and automation by musical position",
        "[daw][history][settings]") {
    run(object({ { "type", "addTrack" }, { "trackId", "a" }, { "name", "Lead" } }));
    run(object({ { "type", "addTrack" }, { "trackId", "b" }, { "name", "Drums" } }));
    run(object({ { "type", "addConnection" }, { "connection", "duck" }, { "trackId", "a" },
            { "slotId", "duck" }, { "peerId", "b" } }));
    const auto initial = describe(session.project());
    tempo(96);
    run(object({ { "type", "setPitchOffset" }, { "pitchOffset", 7 } }));
    run(object({ { "type", "setConnection" }, { "trackId", "a" }, { "slotId", "duck" }, { "amount", 5.5 } }));
    const auto controls = HistoryChange::compare(initial, describe(session.project()));
    REQUIRE(controls.size() == 3);
    REQUIRE(controls[0].after.text == "96 BPM");
    REQUIRE(controls[1].after.text == "7 semis");
    REQUIRE(controls[1].display == HistoryChange::Display::Slider);
    REQUIRE(controls[2].display == HistoryChange::Display::Dial);
    REQUIRE(controls[2].before.text == "8 dB");
    REQUIRE(controls[2].after.text == "5.5 dB");
    const auto parameters = HistoryChange::parameters(object({ { "subject", "Delay" }, { "parameters", Array<var> {
            object({ { "name", "Mix" }, { "continuous", true }, { "from", .2 }, { "to", .7 },
                    { "original", "20%" }, { "edited", "70%" } }),
            object({ { "name", "Mode" }, { "original", "Stereo" }, { "edited", "Mono" } }) } } }));
    REQUIRE(parameters.size() == 2);
    REQUIRE(parameters[0].display == HistoryChange::Display::Dial);
    REQUIRE(parameters[0].before.text == "20%");
    REQUIRE(parameters[0].after.number == .7);
    REQUIRE(parameters[1].display == HistoryChange::Display::Text);

    run(object({ { "type", "addTrack" }, { "trackId", "c" }, { "name", "Bass" } }));
    const auto connected = describe(session.project());
    run(object({ { "type", "setConnection" }, { "trackId", "a" }, { "slotId", "duck" }, { "peerId", "c" } }));
    run(object({ { "type", "moveEffect" }, { "trackId", "a" }, { "slotId", "duck" }, { "insertIndex", 3 } }));
    const auto routing = HistoryChange::compare(connected, describe(session.project()));
    REQUIRE(routing.size() == 2);
    REQUIRE(routing[0].before.text == "1");
    REQUIRE(routing[0].after.text == "4");
    REQUIRE(routing[1].before.text == "Drums");
    REQUIRE(routing[1].after.text == "Bass");

    const auto point = [](double beat, int value) { return controlEvent({ 1, value, 0. }, beat); };
    run(object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "cc" },
            { "startBeat", 0. }, { "lengthBeats", 4. }, { "cc", Array<var> { point(0, 24) } } }));
    const auto replace = [&](const Array<var>& events) {
        const auto before = describe(session.project());
        run(object({ { "type", "setCCLane" }, { "clipId", "cc" }, { "cc", events } }));
        return HistoryChange::compare(before, describe(session.project()));
    };
    const auto single = replace({ point(0, 80) });
    REQUIRE(single.size() == 1);
    REQUIRE(single[0].before.text == "Value 24");
    REQUIRE(single[0].after.text == "Value 80");
    REQUIRE(replace({ point(0, 80), point(2, 45) }).size() == 1);
    REQUIRE(replace({ point(2, 45), point(0, 80) }).empty());
    const auto edited = replace({ point(2, 90), point(0, 12) });
    REQUIRE(edited.size() == 1);
    REQUIRE(edited[0].display == HistoryChange::Display::Automation);
    REQUIRE(edited[0].before.curve->controls.front().value == 80);
    REQUIRE(edited[0].after.curve->controls.back().value == 90);
}

TEST_CASE_METHOD(HistoryFixture, "History shows both values of a gain edit and retains MIDI in mixed comparisons",
        "[daw][history][ui][settings]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "addTrack" }, { "trackId", "bass" }, { "name", "Bass" } }));
    run(object({ { "type", "createClip" }, { "trackId", "bass" }, { "clipId", "riff" },
            { "name", "Turnaround" }, { "startBeat", 0. }, { "lengthBeats", 4. }, { "notes", Array<var> {
                object({ { "beat", 1 }, { "duration", .5 }, { "pitch", 48 } }) } } }));
    const auto before = describe(session.project());
    run(object({ { "type", "setTrackGain" }, { "trackId", "bass" }, { "gain", -8.5 } }));
    const auto gain = HistoryChange::compare(before, describe(session.project()));
    REQUIRE(gain.size() == 1);
    REQUIRE(gain[0].subject == "Bass");
    REQUIRE(gain[0].before.text == "0 dB");
    REQUIRE(gain[0].after.text == "-8.5 dB");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setVisible(true);
    window.setSize(980, 660);
    const KeyPress shortcut('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0);
    const auto show = [&]() -> ListBox* {
        REQUIRE(window.keyPressed(shortcut));
        for (auto* child : window.getChildren()) {
            if (auto* panel = dynamic_cast<NoteReview*>(child); panel && panel->isVisible()) {
                for (auto* item : panel->getChildren()) {
                    if (auto* list = dynamic_cast<ListBox*>(item)) {
                        return list;
                    }
                }
            }
        }
        FAIL("Missing history list");
    };
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    auto* list = show();
    REQUIRE_FALSE(list->isVisible());
    REQUIRE(list->getModel()->getTooltipForRow(0).isEmpty());
    capture("-gain");
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE((double) find(session.transportProject(), "bass")["gain"] == -8.5);
    REQUIRE(window.keyPressed(KeyPress('1')));
    REQUIRE((double) find(session.transportProject(), "bass")["gain"] == 0.);
    REQUIRE((double) find(session.project(), "bass")["gain"] == -8.5);
    REQUIRE(window.keyPressed(KeyPress('2')));
    REQUIRE((double) find(session.transportProject(), "bass")["gain"] == -8.5);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    run(object({ { "type", "batch" }, { "commands", Array<var> {
        object({ { "type", "setPan" }, { "trackId", "bass" }, { "pan", -.35 } }),
        object({ { "type", "setMute" }, { "trackId", "bass" }, { "mute", true } }),
        object({ { "type", "editNotes" }, { "clipId", "riff" }, { "edits", Array<var> {
                object({ { "index", 0 }, { "pitch", 52 } }) } } })
    } } }));
    const int revision = session.revision();
    list = show();
    REQUIRE(list->isVisible());
    REQUIRE(list->getModel()->getNumRows() == 3);
    REQUIRE(list->getModel()->getTooltipForRow(0).isEmpty());
    REQUIRE(list->getModel()->getTooltipForRow(1).contains("On"));
    REQUIRE(list->getModel()->getTooltipForRow(2) == "Bass");
    const auto sidebar = list->getBounds();
    capture("-pan");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::leftKey)));
    REQUIRE_FALSE(list->isVisible());
    REQUIRE(list->getModel()->getNumRows() == 1);
    REQUIRE(list->getModel()->getTooltipForRow(0).isEmpty());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(list->getBounds() == sidebar);
    REQUIRE(list->getModel()->getNumRows() == 3);
    list->selectRow(2);
    REQUIRE(window.keyPressed(KeyPress('1')));
    capture("-mixed");
    list->selectRow(1);
    REQUIRE(window.keyPressed(KeyPress(']')));
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(session.revision() == revision);
    run(object({ { "type", "undo" } }));
    REQUIRE(HistoryChange::compare(before, describe(session.project())).size() == 1);

    const auto independent = describe(session.project());
    run(object({ { "type", "duplicateClip" }, { "clipId", "riff" }, { "newId", "copy" } }));
    const auto linked = HistoryChange::compare(independent, describe(session.project()));
    REQUIRE_FALSE(linked.empty());
    REQUIRE(linked.front().label == "Linked clips");
    REQUIRE(linked.front().before.text == "Only this clip");
    REQUIRE(linked.front().after.text == "2 clips share edits");
    REQUIRE(linked.front().after.detail == "Bars 1, 2");
    show();
    capture("-links");
}

TEST_CASE_METHOD(HistoryFixture, "History tips follow clipped cells as the sidebar resizes", "[daw][history][ui]") {
    run(object({ { "type", "addTrack" }, { "trackId", "a" }, { "name", "Orchestral strings" } }));
    run(object({ { "type", "setTrackGain" }, { "trackId", "a" }, { "gain", -4.25 } }));
    const auto log = run(object({ { "type", "inspectEditHistory" }, { "review", true } }));
    HistoryTimeline timeline(log, inspect());
    timeline.points[timeline.current].created = Time::getCurrentTime() - RelativeTime::minutes(50);
    EditHistory history(fold, std::move(timeline), [&](var request) { return run(request); },
            [](const var&, const var&) {});
    history.setSize(432, 616);
    auto* viewport = dynamic_cast<Viewport*>(history.findChildWithID("branches"));
    REQUIRE(viewport);
    auto* tree = viewport->getViewedComponent();
    auto* tips = dynamic_cast<TooltipClient*>(tree);
    REQUIRE(tips);
    const auto hover = [&](float x) {
        const Point<float> pos(x, 16.f);
        const auto time = Time::getCurrentTime();
        tree->mouseMove({ Desktop::getInstance().getMainMouseSource(), pos, {}, 0.f, 0.f, 0.f, 0.f, 0.f,
                tree, tree, time, pos, time, 0, false });
        return tips->getTooltip();
    };
    // Compare the painted age against the same right-aligned text without a column constraint.
    const auto row = tree->createComponentSnapshot({ tree->getWidth() - 86, 0, 86, 32 });
    Image reference(Image::RGB, 86, 32, true);
    Graphics g(reference);
    g.fillAll(row.getPixelAt(0, 0));
    g.setFont(FontOptions(13.f));
    g.setColour(fold.mutedText);
    g.drawText("50 min ago", 0, 0, 74, 32, Justification::centredRight);
    for (int y = 4; y < 28; ++y) {
        for (int x = 0; x < 74; ++x) {
            if (row.getPixelAt(x, y) != reference.getPixelAt(x, y)) {
                FAIL("Age was clipped or misaligned");
            }
        }
    }
    REQUIRE(hover(180.f) == "Track Orchestral strings");
    REQUIRE(hover(80.f).isEmpty());
    history.setSize(589, 828);
    REQUIRE(hover(245.f).isEmpty());
}

TEST_CASE("Pitch curve summaries distinguish clearing bends from other expression and mixed edits",
        "[daw][history][expression]") {
    Phrase phrase;
    phrase.notes = { { 64, 90, 0., 1., "a" } };
    auto& shape = phrase.notes[0].expression;
    shape.points = { { 0.f, 0.f, {} }, { 1.f, 1.f, {} } };
    const var bent = events(phrase)["notes"];
    shape.points.clear();
    const auto cleared = NoteComparison::summarize(bent, events(phrase)["notes"]);
    REQUIRE(cleared.field == "pitchCurve");
    REQUIRE((int) cleared.after == 64);
    shape.modulation[1].points = { { 0.f, 0.f, {} }, { 1.f, .5f, {} } };
    const var modulated = events(phrase)["notes"];
    REQUIRE(NoteComparison::summarize(bent, modulated).field.isEmpty());
    shape.modulation[1].points.back().pitch = .8f;
    REQUIRE(NoteComparison::summarize(modulated, events(phrase)["notes"]).field.isEmpty());
}

TEST_CASE_METHOD(HistoryFixture, "Pitch curve edits show the note and both contours on one scale",
        "[daw][history][ui][expression]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "addTrack" }, { "trackId", "bells" }, { "name", "Bells" } }));
    Phrase phrase;
    phrase.tempoBpm = 120;
    phrase.notes = { { 64, 90, 0., 4., "a" }, { 50, 88, 0., 4., "b" } };
    run(object({ { "type", "createClip" }, { "trackId", "bells" }, { "clipId", "part" }, { "name", "Pattern 3" },
            { "startBeat", 0 }, { "lengthBeats", 32 }, { "notes", events(phrase)["notes"] } }));
    auto& shape = phrase.notes[0].expression;
    shape.range = 12;
    shape.points = { { 0.f, 0.f, { { .75, .1 }, .12 } }, { .7f, 6.f, { { .3, .9 }, .12 } }, { 1.f, 0.f, {} } };
    const auto apply = [&] {
        run(object({ { "type", "setNotes" }, { "clipId", "part" }, { "notes", events(phrase)["notes"] } }));
    };
    apply();
    shape.points[1].pitch = -4.f;
    apply();
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1240, 780);
    window.setVisible(true);
    REQUIRE(window.keyPressed(KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    NoteReview* panel = nullptr;
    for (auto* child : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(child)) {
            panel = review;
        }
    }
    REQUIRE(panel);
    auto* history = dynamic_cast<EditHistory*>(panel->findChildWithID("history"));
    REQUIRE(history);
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
        File output(path.replace(".png", light ? "-curve-mesa.png" : "-curve.png"));
        output.deleteFile();
        FileOutputStream out(output);
        const auto capture = panel->createComponentSnapshot(panel->getLocalBounds(), true, 2.f);
        REQUIRE(PNGImageFormat().writeImageToStream(capture, out));
    }
    const Theme palette(light);
    for (bool firstBend : { false, true }) {
        if (firstBend) {
            REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
        }
        const auto& point = history->target(false).point;
        REQUIRE(point.caption() == "Edit pitch curve");
        REQUIRE(point.changeFrom(point) == "E3");
        const auto image = panel->createComponentSnapshot(history->details().withTrimmedTop(36));
        const auto extent = [&](Colour colour) {
            Rectangle<int> pixels;
            for (int x = 90; x < image.getWidth(); ++x) {
                for (int y = 0; y < image.getHeight(); ++y) {
                    const auto pixel = image.getPixelAt(x, y);
                    if (std::abs(pixel.getRed() - colour.getRed()) < 18
                            && std::abs(pixel.getGreen() - colour.getGreen()) < 18
                            && std::abs(pixel.getBlue() - colour.getBlue()) < 18) {
                        pixels = pixels.getUnion({ x, y, 1, 1 });
                    }
                }
            }
            return pixels;
        };
        const auto before = extent(palette.copper);
        const auto after = extent(palette.master);
        REQUIRE_FALSE(before.isEmpty());
        REQUIRE(after.getHeight() > 35);
        if (firstBend) {
            REQUIRE(before.getHeight() < 25);
            REQUIRE(after.getY() < before.getY());
        } else {
            REQUIRE(before.getHeight() > 35);
            REQUIRE(before.getY() < after.getY());
        }
    }
}

TEST_CASE_METHOD(HistoryFixture, "Dense history passages retain vertical space and navigation in the sidebar",
        "[daw][history][ui][dense]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "renameProject" }, { "name", "Low Orbit" } }));
    run(object({ { "type", "addTrack" }, { "trackId", "lead" }, { "name", "PWM Lead" } }));
    Array<var> notes, edits;
    for (int i = 0; i < 154; ++i) {
        const int pitch = 42 + i * 7 % 29;
        notes.add(object({ { "beat", i * .25 }, { "duration", .24 }, { "pitch", pitch } }));
        edits.add(object({ { "index", i }, { "pitch", pitch + 3 } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "lead" }, { "clipId", "riff" }, { "name", "PWM Lead" },
            { "startBeat", 0 }, { "lengthBeats", 40 }, { "notes", notes } }));
    run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    run(object({ { "type", "createVariation" }, { "name", "transpose" } }));
    run(object({ { "type", "editNotes" }, { "clipId", "riff" }, { "edits", edits } }));
    run(object({ { "type", "setTrackGain" }, { "trackId", "lead" }, { "gain", -4.25 } }));
    run(object({ { "type", "setPan" }, { "trackId", "lead" }, { "pan", .3 } }));
    run(object({ { "type", "setPitchOffset" }, { "pitchOffset", 3 } }));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setVisible(true);
    REQUIRE(window.keyPressed(KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    for (int i = 0; i < 3; ++i) {
        REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    }
    NoteReview* panel = nullptr;
    for (auto* child : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(child)) {
            panel = review;
        }
    }
    REQUIRE(panel);
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", "-dense" + suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    auto* history = dynamic_cast<EditHistory*>(panel->findChildWithID("history"));
    REQUIRE(history);
    const auto& point = history->target(false).point;
    REQUIRE(point.caption() == "Edit note pitch");
    REQUIRE(point.subject == "PWM Lead");
    REQUIRE(point.kind == "Clip");
    REQUIRE(point.changeFrom(point) == "154 notes");
    const auto details = history->details().withTrimmedTop(60);
    const auto overlay = panel->createComponentSnapshot(details);
    REQUIRE(window.keyPressed(KeyPress('1')));
    const auto before = panel->createComponentSnapshot(details);
    REQUIRE(window.keyPressed(KeyPress('2')));
    const auto after = panel->createComponentSnapshot(details);
    for (int y = 0; y < overlay.getHeight(); ++y) {
        for (int x = 0; x < overlay.getWidth(); ++x) {
            if (overlay.getPixelAt(x, y) != before.getPixelAt(x, y) || overlay.getPixelAt(x, y) != after.getPixelAt(x, y)) {
                FAIL("Switching audition sides changed the note overlay");
            }
        }
    }
    capture("");
    window.setSize(980, 660);
    capture("-small");
    // Measure actual note hit regions on the first page across the pitch range.
    panel->createComponentSnapshot(panel->getLocalBounds());
    Rectangle<int> marks;
    const auto time = Time::getCurrentTime();
    for (int y = 0; y < panel->getHeight(); ++y) {
        for (int x = 80; x < panel->getWidth(); x += 8) {
            const Point<float> pos((float) x, (float) y);
            panel->mouseMove({ Desktop::getInstance().getMainMouseSource(), pos, {}, 0.f, 0.f, 0.f, 0.f, 0.f,
                    panel, panel, time, pos, time, 0, false });
            if (panel->getTooltip().contains("Velocity")) {
                marks = marks.getUnion(panel->hoverBounds());
                break;
            }
        }
    }
    REQUIRE(marks.getHeight() >= 90);
    REQUIRE(window.keyPressed(KeyPress(']')));
    REQUIRE(window.keyPressed(KeyPress('[')));
}

TEST_CASE_METHOD(HistoryFixture, "Edit history navigates the live journal and saved branches without moving undo",
        "[daw][history][ui][tree]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "renameProject" }, { "name", "Low Orbit" } }));
    run(object({ { "type", "addTrack" }, { "trackId", "keys" }, { "name", "Keys" } }));
    Array<var> notes;
    for (int i = 0; i < 32; ++i) {
        notes.add(object({ { "beat", i * .5 }, { "duration", .375 }, { "pitch", 60 + i * 5 % 8 } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" }, { "name", "Glass" },
            { "startBeat", 0 }, { "lengthBeats", 16 }, { "notes", notes } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    const auto change = [&](int i, int pitch) {
        run(object({ { "type", "editNotes" }, { "clipId", "a" },
                { "edits", Array<var> { object({ { "index", i }, { "pitch", pitch } }) } } }));
    };
    run(object({ { "type", "setTrackGain" }, { "trackId", "keys" }, { "gain", -3. } }));
    run(object({ { "type", "setPan" }, { "trackId", "keys" }, { "pan", .3 } }));
    run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    run(object({ { "type", "createVariation" }, { "name", "High tide" } }));
    change(1, 69);
    change(3, 68);
    change(6, 67);
    const auto saved = run(object({ { "type", "createVersion" }, { "name", "Lift" } }));
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    change(3, 62);
    change(4, 66);
    run(object({ { "type", "undo" } }));
    change(2, 68);
    run(object({ { "type", "createVersion" }, { "name", "Verse" } }));
    change(7, 65);
    change(8, 64);
    change(9, 67);
    const int revision = session.revision();
    const auto selection = session.selection();
    const auto log = edits();
    const HistoryTimeline timeline(log, inspect());
    const auto& points = timeline.points;
    const int tip = timeline.current;
    REQUIRE(points[tip].id == log["entries"].getArray()->getLast()["id"].toString());
    REQUIRE(points[points[tip].before].id == log["entries"].getArray()->getLast()["beforeId"].toString());
    REQUIRE(timeline.lanes == 3);
    REQUIRE(points[tip].icon == Icon::Keys);
    REQUIRE(points[5].icon == Icon::Knob);
    REQUIRE(points[6].icon == Icon::Slider);
    // A fork remains visible even when its initial score matches the parent.
    const auto liftPoint = std::find_if(points.begin(), points.end(), [&](const auto& point) {
        return point.id == saved["revisionId"].toString();
    });
    REQUIRE(liftPoint != points.end());
    REQUIRE(liftPoint->before >= 0);
    const auto& fork = points[liftPoint->before];
    REQUIRE(fork.fork);
    REQUIRE(fork.branch == "High tide");
    REQUIRE(fork.parent >= 0);
    REQUIRE(points[fork.parent].label == "Sketch");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    Amaranth::PresetMidiEditor* editor = nullptr;
    for (auto* component : window.getChildren()) {
        if (auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(component); roll && roll->isVisible()) {
            editor = roll;
        }
    }
    REQUIRE(editor);
    const auto original = editor->getBounds();
    const KeyPress shortcut('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0);
    REQUIRE(window.keyPressed(shortcut));
    const auto child = [](Component& parent, const String& name) -> Component* {
        for (auto* component : parent.getChildren()) {
            if (component->getName() == name) {
                return component;
            }
        }
        FAIL("Missing " << name);
    };
    auto* undoButton = dynamic_cast<Button*>(child(window, "Undo"));
    REQUIRE(undoButton);
    REQUIRE(undoButton->getTooltip().startsWith("Undo " + session.nextEdit(true)));
    REQUIRE_FALSE(child(window, "Redo")->isEnabled());
    auto* toolbar = dynamic_cast<Button*>(child(window, "Edit history"));
    REQUIRE(toolbar);
    window.setVisible(true);
    REQUIRE(toolbar->getToggleState());
    REQUIRE(toolbar->getX() == child(window, "Redo")->getRight());
    Component::SafePointer<NoteReview> panel;
    for (auto* component : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(component)) {
            panel = review;
        }
    }
    REQUIRE(panel);
    auto* history = dynamic_cast<EditHistory*>(child(*panel, "Edit history"));
    REQUIRE(history);
    auto* viewport = dynamic_cast<Viewport*>(history->findChildWithID("branches"));
    REQUIRE(viewport);
    auto* tree = viewport->getViewedComponent();
    REQUIRE(tree);
    const auto verifyLayout = [&] {
        REQUIRE(panel->getY() >= toolbar->getBottom());
        REQUIRE(panel->getY() < window.getHeight() / 10);
        REQUIRE(panel->getBottom() == window.getHeight());
        REQUIRE(panel->getRight() == window.getWidth());
        REQUIRE(panel->getWidth() < window.getWidth() / 2);
        REQUIRE(editor->isVisible());
        const auto point = editor->getBounds().getCentre();
        auto* hit = window.getComponentAt(point);
        REQUIRE((hit == editor || editor->isParentOf(hit)));
        REQUIRE_FALSE(child(*panel, "Overlay")->isVisible());
        const auto before = child(*panel, "Before")->getBounds();
        const auto after = child(*panel, "After")->getBounds();
        REQUIRE(before.getRight() <= after.getX());
        REQUIRE(before.getWidth() == after.getWidth());
        REQUIRE(before.getY() >= viewport->getBottom());
        REQUIRE(history->details().contains(after));
        REQUIRE(viewport->getWidth() == panel->getWidth());
        REQUIRE(viewport->getHeight() >= 6 * 32);
        REQUIRE(viewport->getHeight() % 32 == 0);
        REQUIRE(history->details().getHeight() >= 214);
        REQUIRE(panel->getComponentAt(before.getCentre()) == child(*panel, "Before"));
        REQUIRE(panel->getComponentAt(after.getCentre()) == child(*panel, "After"));
        const auto close = child(*panel, "Close comparison")->getBounds();
        REQUIRE(close.getRight() == panel->getWidth() - 12);
    };
    const auto locatePoint = [&](int index) {
        const auto at = Time::getCurrentTime();
        const int height = tree->getHeight() / (int) points.size();
        const Point<float> pos(tree->getWidth() * .5f, tree->getHeight() - height * (index + .5f));
        viewport->setViewPosition(0, jmax(0, ((int) pos.y / height - 1) * height));
        REQUIRE(viewport->getViewArea().contains(pos.roundToInt()));
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), pos, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, tree, tree, at, pos, at, 1, false);
    };
    REQUIRE(history->target(false).current);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(history->target(false).point.id == points[tip - 1].id);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::upKey)));
    REQUIRE(history->target(false).current);
    int lift = -1;
    int earlier = -1;
    for (int i = 0; i <= tip; ++i) {
        if (points[i].id == saved["revisionId"].toString()) {
            lift = i;
        }
        if (points[i].retainedLabel.isNotEmpty()) {
            earlier = i;
        }
    }
    REQUIRE(lift > 0);
    REQUIRE(earlier > 0);
    tree->mouseDown(locatePoint(earlier));
    REQUIRE(history->target(false).point.id == points[earlier].id);
    REQUIRE(history->target(true).point.id == points[points[earlier].before].id);
    tree->mouseDown(locatePoint(lift));
    REQUIRE(history->target(false).point.id == points[lift].id);
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    verifyLayout();
    REQUIRE(editor->getBounds() == original);
    capture("");
    tree->mouseUp(locatePoint(lift));
    auto* headphones = dynamic_cast<Button*>(child(*history, "Audition"));
    REQUIRE(headphones);
    REQUIRE_FALSE(child(*panel, "Before")->isEnabled());
    REQUIRE_FALSE(child(*panel, "After")->isEnabled());
    REQUIRE(&session.transport() == &session.audio());
    session.audio().seek(2.75, true);
    headphones->onClick();
    REQUIRE(headphones->getToggleState());
    REQUIRE(child(*panel, "Before")->isEnabled());
    REQUIRE(child(*panel, "After")->isEnabled());
    const auto* after = &session.transport();
    REQUIRE(after != &session.audio());
    capture("-audition");
    run(object({ { "type", "stop" } }));
    REQUIRE(window.keyPressed(KeyPress('1')));
    const auto* before = &session.transport();
    REQUIRE(before != after);
    REQUIRE(window.keyPressed(KeyPress('2')));
    REQUIRE(&session.transport() == after);
    tree->mouseDown(locatePoint(earlier));
    REQUIRE(history->target(false).point.id == points[earlier].id);
    REQUIRE(&session.transport() != &session.audio());
    tree->mouseDown(locatePoint(tip));
    REQUIRE(history->target(false).current);
    REQUIRE(&session.transport() != &session.audio());
    REQUIRE(window.keyPressed(KeyPress('A')));
    tree->mouseDown(locatePoint(lift));
    tree->mouseUp(locatePoint(lift));
    REQUIRE(&session.transport() == &session.audio());
    auto* tips = dynamic_cast<TooltipClient*>(tree);
    REQUIRE(tips);
    tree->mouseMove(locatePoint(lift));
    REQUIRE(tips->getTooltip().isEmpty());
    REQUIRE(history->target(false).point.id == points[lift].id);
    capture("-hover");
    tree->mouseExit(locatePoint(lift));
    REQUIRE(tips->getTooltip().isEmpty());
    const auto hover = [&](Point<float> p) {
        const auto now = Time::getCurrentTime();
        panel->mouseMove({ Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(),
                1.f, 0.f, 0.f, 0.f, 0.f, panel, panel, now, p, now, 0, false });
        REQUIRE((panel->getTooltip().isEmpty() || panel->hoverBounds().contains(p.toInt())));
        return panel->getTooltip();
    };
    const auto origin = history->details().getTopLeft().toFloat().translated(0.f, 8.f);
    REQUIRE(hover(origin + Point<float>(40.f, 100.f)).isEmpty());
    const auto bar = hover(origin + Point<float>(200.f, 16.f));
    REQUIRE(bar.contains("2 linked clips"));
    window.setSize(980, 660);
    verifyLayout();
    REQUIRE(toolbar->getX() == child(window, "Redo")->getRight());
    REQUIRE(toolbar->getRight() + 6 <= child(window, "Return to start")->getX());
    capture("-small");
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(&session.transport() != &session.audio());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE_FALSE(toolbar->getToggleState());
    REQUIRE_FALSE(panel->isVisible());
    const auto panelHeight = panel->getHeight();
    toolbar->onClick();
    REQUIRE(toolbar->getToggleState());
    auto* close = dynamic_cast<Button*>(window.getComponentAt(window.getWidth() - 27, window.getHeight() - panelHeight + 18));
    REQUIRE(close);
    REQUIRE(close->getName() == "Close comparison");
    close->onClick();
    REQUIRE_FALSE(toolbar->getToggleState());
    REQUIRE(window.keyPressed(shortcut));
    REQUIRE(window.keyPressed(shortcut));
    REQUIRE_FALSE(toolbar->getToggleState());
    REQUIRE(session.revision() == revision);
    REQUIRE(session.selection() == selection);
    REQUIRE(JSONUtils::deepEqual(log, edits()));
    run(object({ { "type", "undo" } }));
    REQUIRE((int) run(object({ { "type", "inspectClip" }, { "clipId", "a" } }))["notes"][9]["pitch"] == 65);
}


TEST_CASE_METHOD(HistoryFixture, "Prior scores are optional and mixer actions keep distinct history marks",
        "[daw][history][tree]") {
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    run(object({ { "type", "setMute" }, { "trackId", "keys" }, { "mute", true } }));
    run(object({ { "type", "batch" }, { "commands", Array<var> {
            object({ { "type", "setSolo" }, { "trackId", "keys" }, { "solo", true } }) } } }));
    run(object({ { "type", "addConnection" }, { "trackId", "keys" }, { "slotId", "roomSend" },
            { "connection", "send" } }));
    run(object({ { "type", "bypassEffect" }, { "trackId", "keys" }, { "slotId", "roomSend" }, { "bypass", true } }));
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    for (int bpm : { 94, 106 }) {
        tempo(bpm);
        run(object({ { "type", "openProject" }, { "path", path } }));
    }
    const auto log = run(object({ { "type", "inspectEditHistory" }, { "review", true } }));
    HistoryTimeline model(log, inspect());
    REQUIRE(model.points[2].icon == Icon::Mute);
    REQUIRE(model.points[3].icon == Icon::Solo);
    REQUIRE(model.points[5].icon == Icon::Power);
    REQUIRE(model.priorScores == 2);
    const int revision = session.revision();
    EditHistory browser(fold, std::move(model), [&](var request) { return run(request); },
            [](const var&, const var&) {});
    browser.setSize(432, 616);
    auto* toggle = dynamic_cast<Button*>(browser.findChildWithID("priorScores"));
    REQUIRE(toggle);
    REQUIRE(toggle->isVisible());
    REQUIRE_FALSE(toggle->getToggleState());
    REQUIRE((int) browser.target(true).score["tempo"] != 106);
    const auto toggleScores = [&] {
        toggle->triggerClick();
        MessageManager::getInstance()->runDispatchLoopUntil(150);
    };
    const auto capture = [&] {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_PRIOR_SCORES", {}); path.isNotEmpty()) {
            const auto name = toggle->getToggleState() ? "shown.png" : "hidden.png";
            FileOutputStream out(File(path).getChildFile(name));
            REQUIRE(PNGImageFormat().writeImageToStream(browser.createComponentSnapshot(browser.getLocalBounds()), out));
        }
    };
    const auto height = browser.getHeight();
    capture();
    toggleScores();
    capture();
    REQUIRE(browser.getHeight() == height);
    REQUIRE((int) browser.target(true).score["tempo"] == 106);
    browser.keyPressed(KeyPress(KeyPress::leftKey));
    REQUIRE((int) browser.target(false).score["tempo"] == 106);
    toggleScores();
    REQUIRE(browser.getHeight() == height);
    REQUIRE(browser.target(false).current);
    REQUIRE(session.revision() == revision);
}

TEST_CASE_METHOD(HistoryFixture, "A long edit log reuses adjacent scores and reaches both limits",
        "[daw][history][tree]") {
    for (int i = 0; i < 90; ++i) {
        tempo(80 + i);
        if (i == 30) {
            run(object({ { "type", "createVersion" }, { "name", "Middle" } }));
            // Keep the next edit in a distinct timestamp from the saved checkpoint.
            Thread::sleep(3);
        }
    }
    const auto revision = session.revision();
    int reads = 0;
    int first = 0;
    int last = 0;
    EditHistory browser(fold, HistoryTimeline(edits(), inspect()), [&](const var& request) {
        ++reads;
        return run(request);
    }, [&](const var& a, const var& b) {
        first = a["tempo"];
        last = b["tempo"];
    });
    browser.setSize(432, 616);
    auto* viewport = dynamic_cast<Viewport*>(browser.findChildWithID("branches"));
    REQUIRE(viewport);
    REQUIRE(viewport->getViewPositionY() == 0);
    REQUIRE(first == 168);
    REQUIRE(last == 169);
    REQUIRE(reads == 2);
    const auto click = [&](const String& label) {
        for (auto* child : browser.getChildren()) {
            if (auto* button = dynamic_cast<TextButton*>(child); button && button->getName() == label) {
                button->onClick();
                return;
            }
        }
        FAIL("Missing " << label);
    };
    click("Checkpoints");
    REQUIRE(reads == 2);
    REQUIRE(viewport->getViewPositionY() == 0);
    click("All paths");
    browser.keyPressed(KeyPress(KeyPress::downKey));
    REQUIRE(first == 167);
    REQUIRE(last == 168);
    REQUIRE(reads == 3);
    browser.keyPressed(KeyPress(KeyPress::endKey));
    REQUIRE(first == 120);
    REQUIRE(last == 120);
    REQUIRE(viewport->getViewPositionY() > 0);
    browser.keyPressed(KeyPress(KeyPress::upKey));
    REQUIRE(first == 120);
    REQUIRE(last == 80);
    click("Go to current");
    REQUIRE(last == 169);
    REQUIRE(viewport->getViewPositionY() == 0);
    REQUIRE(session.revision() == revision);
    REQUIRE((int) session.project()["tempo"] == 169);
}

TEST_CASE_METHOD(HistoryFixture, "History menu ages share a muted trailing edge", "[daw][history][ui]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    const int scale = GENERATE(1, 2);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    auto& style = window.getLookAndFeel();
    const Theme palette(light);
    const auto now = Time::getCurrentTime();
    PopupMenu::Item items[] { { "Transpose" }, { "Main" }, { "Main" } };
    items[0].shortcutKeyDescription = HistoryTimeline::age(now - RelativeTime::seconds(221), now);
    items[1].shortcutKeyDescription = HistoryTimeline::age(now - RelativeTime::minutes(5), now);
    items[2].shortcutKeyDescription = "Auto, " + HistoryTimeline::age(now - RelativeTime::minutes(10), now);
    int width = 0;
    int height = 0;
    for (const auto& item : items) {
        int ideal = 0;
        style.getIdealPopupMenuItemSize(item.text + "   " + item.shortcutKeyDescription, false, 0, ideal, height);
        width = jmax(width, ideal);
    }
    Image rows(Image::RGB, width * scale, height * scale * 3, true);
    Graphics g(rows);
    g.fillAll(palette.surface);
    g.addTransform(AffineTransform::scale((float) scale));
    int edge = -1;
    for (int i = 0; i < 3; ++i) {
        const bool highlighted = i == 1;
        style.drawPopupMenuItemWithOptions(g, { 0, height * i, width, height }, highlighted, items[i], {});
        const auto background = highlighted ? palette.areaSelection : palette.surface;
        const auto ink = highlighted ? palette.text.withAlpha(.78f) : palette.mutedText;
        int right = 0;
        bool muted = false;
        for (int y = (i * height + 2) * scale; y < ((i + 1) * height - 2) * scale; ++y) {
            for (int x = rows.getWidth() / 2; x < rows.getWidth() - 2 * scale; ++x) {
                auto pixel = rows.getPixelAt(x, y);
                if (pixel != background) {
                    right = jmax(right, x);
                    muted |= pixel == background.overlaidWith(ink);
                }
            }
        }
        REQUIRE(right > rows.getWidth() - 24 * scale);
        REQUIRE(right <= rows.getWidth() - 20 * scale);
        if (edge >= 0) {
            REQUIRE(std::abs(edge - right) <= scale);
        }
        edge = right;
        if (!highlighted) {
            REQUIRE(muted);
        }
    }
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty() && scale == 2) {
        const File target(path.replace(".png", light ? "-menu-mesa.png" : "-menu.png"));
        MemoryOutputStream image;
        REQUIRE(PNGImageFormat().writeImageToStream(rows, image));
        REQUIRE(target.replaceWithData(image.getData(), image.getDataSize()));
    }
}

TEST_CASE("History ages switch to a short date at 24 elapsed hours", "[daw][history][tree]") {
    const Time now(2026, 11, 30, 12, 0, 0);
    const auto age = [&](int seconds) { return HistoryTimeline::age(now - RelativeTime::seconds(seconds), now); };
    REQUIRE(age(-4) == "Just now");
    REQUIRE(age(59) == "Just now");
    REQUIRE(age(60) == "1 min ago");
    REQUIRE(age(3599) == "59 min ago");
    REQUIRE(age(3600) == "1 hr ago");
    REQUIRE(age(86399) == "23 hr ago");
    REQUIRE(age(86400) == "Dec 29");
    REQUIRE(age(86400 * 21) == "Dec 9");
    REQUIRE(HistoryTimeline::age({}, now).isEmpty());
}

TEST_CASE_METHOD(HistoryFixture, "An open edit review follows live edits and keeps a fresh variation visible",
        "[daw][history][tree]") {
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setVisible(true);
    const auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(50); };
    const KeyPress shortcut('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0);
    REQUIRE(window.keyPressed(shortcut));
    Component::SafePointer<NoteReview> panel;
    for (auto* child : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(child)) {
            panel = review;
        }
    }
    REQUIRE(panel);
    REQUIRE(panel->keyPressed(KeyPress(']')));
    REQUIRE(panel->keyPressed(KeyPress(KeyPress::leftKey)));
    REQUIRE(panel->createComponentSnapshot(panel->getLocalBounds()).isValid());
    REQUIRE_FALSE(session.dirty());
    ListBox* changes = nullptr;
    EditHistory* tree = nullptr;
    for (auto* child : panel->getChildren()) {
        if (auto* rows = dynamic_cast<ListBox*>(child)) {
            changes = rows;
        }
        if (auto* history = dynamic_cast<EditHistory*>(child)) {
            tree = history;
        }
    }
    REQUIRE(tree);
    REQUIRE(changes);
    const auto check = [&](const String& text) {
        flush();
        REQUIRE(panel);
        REQUIRE(panel->isVisible());
        REQUIRE(changes->getModel()->getNumRows() == 1);
        REQUIRE(tree->target(false).point.edited == text);
        REQUIRE(changes->getModel()->getTooltipForRow(0).isEmpty());
    };
    tempo(111);
    check("111 BPM");
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(&session.transport() != &session.audio());
    tempo(108);
    check("108 BPM");
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE_FALSE(tree->listening());
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    check("111 BPM");
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    check("108 BPM");
    const auto saved = run(object({ { "type", "createVersion" }, { "name", "Original" } }));
    flush();
    REQUIRE(panel);
    const auto branch = run(object({ { "type", "createVariation" }, { "name", "Transpose" } }));
    flush();
    REQUIRE(panel);
    REQUIRE(panel->isVisible());
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    capture("-fork");
    REQUIRE(tree->forkDescription().contains("Transpose"));
    REQUIRE(tree->forkDescription().contains("Main"));
    const HistoryTimeline fresh(edits(), inspect());
    REQUIRE(fresh.lanes == 2);
    REQUIRE(fresh.points.size() == 2);
    const auto& start = fresh.points[fresh.current];
    REQUIRE(start.fork);
    REQUIRE(start.branch == "Transpose");
    REQUIRE(start.id == edits()["baseId"].toString());
    REQUIRE(start.parent >= 0);
    REQUIRE(fresh.points[start.parent].id == saved["revisionId"].toString());
    run(object({ { "type", "setPitchOffset" }, { "pitchOffset", 3 } }));
    check("3 semis");
    capture("-pitch");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    const auto inspected = tree->target(false).point.id;
    tempo(114);
    flush();
    REQUIRE(panel);
    REQUIRE(tree->target(false).point.id == inspected);
    REQUIRE_FALSE(tree->target(false).current);
    capture("-live");
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    flush();
    REQUIRE(panel);
    const HistoryTimeline main(edits(), inspect());
    const auto fork = std::find_if(main.points.begin(), main.points.end(), [&](const auto& point) {
        return point.id == branch["revisionId"].toString();
    });
    REQUIRE(fork != main.points.end());
    REQUIRE(fork->fork);
    REQUIRE(fork->branch == "Transpose");
    run(object({ { "type", "newProject" } }));
    flush();
    REQUIRE_FALSE(panel);
}

}

TEST_CASE_METHOD(HistoryFixture, "History actions follow the displayed side and protect the departing score",
        "[daw][history][tree][ui]") {
    tempo(82);
    tempo(88);
    tempo(96);
    tempo(112);
    TemporaryFile theme(".theme");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(980, 660);
    window.setVisible(true);
    const auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(60); };
    auto menu = window.fileMenu();
    PopupMenu::MenuItemIterator items(menu, true);
    while (items.next()) {
        if (items.getItem().text == "Edit history") {
            items.getItem().action();
            break;
        }
    }
    Component::SafePointer<NoteReview> panel;
    for (auto* child : window.getChildren()) {
        if (auto* review = dynamic_cast<NoteReview*>(child)) {
            panel = review;
        }
    }
    REQUIRE(panel);
    EditHistory* history = nullptr;
    for (auto* child : panel->getChildren()) {
        if (auto* browser = dynamic_cast<EditHistory*>(child)) {
            history = browser;
        }
    }
    REQUIRE(history);
    const auto button = [&](String name) -> TextButton* {
        for (auto* child : history->getChildren()) {
            if (auto* item = dynamic_cast<TextButton*>(child); item && item->getName() == name) {
                return item;
            }
        }
        FAIL("Missing " << name);
    };
    const auto prompt = [&](TextButton* action) {
        REQUIRE(action->isEnabled());
        REQUIRE(history->getComponentAt(action->getBounds().getCentre()) == action);
        if (action->getName() == "More actions") {
            chooseHistoryAction(*history, "New variation from here");
        } else {
            action->onClick();
        }
        flush();
        auto* dialog = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
        REQUIRE(dialog);
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            File file(path.replace(".png", "-" + action->getName().upToFirstOccurrenceOf(" ", false, false) + ".png"));
            file.deleteFile();
            FileOutputStream out(file);
            REQUIRE(PNGImageFormat().writeImageToStream(dialog->createComponentSnapshot(dialog->getLocalBounds()), out));
        }
        return dialog;
    };
    REQUIRE(history->target(false).point.run.getLength() == 4);
    REQUIRE((int) history->target(true).score["tempo"] == 120);
    REQUIRE(history->keyPressed(KeyPress(KeyPress::returnKey)));
    REQUIRE((int) history->target(true).score["tempo"] == 96);
    auto* restore = button("Return here");
    auto* branch = button("More actions");
    REQUIRE_FALSE(restore->isEnabled());
    REQUIRE(branch->isVisible());
    const int latest = branch->getBounds().getCentreX();
    REQUIRE(window.keyPressed(KeyPress('1')));
    REQUIRE(restore->isEnabled());
    REQUIRE(branch->getBounds().getCentreX() == latest);
    REQUIRE(restore->getRight() == branch->getX());
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
        File output(path.replace(".png", "-actions.png"));
        output.deleteFile();
        FileOutputStream out(output);
        const auto bounds = restore->getBounds().getUnion(branch->getBounds()).expanded(5);
        REQUIRE(PNGImageFormat().writeImageToStream(panel->createComponentSnapshot(bounds, true, 2.f), out));
    }
    for (int scale : { 1, 2 }) {
        const auto image = branch->createComponentSnapshot(branch->getLocalBounds(), true, (float) scale);
        const auto tint = branch->findColour(TextButton::textColourOffId);
        const auto fill = branch->findColour(TextButton::buttonColourId);
        const auto threshold = tint.interpolatedWith(fill, .5f).getGreen();
        Rectangle<int> ink;
        for (int y = 0; y < image.getHeight(); ++y) {
            for (int x = 0; x < image.getWidth(); ++x) {
                if (image.getPixelAt(x, y).getGreen() > threshold) {
                    ink = ink.getUnion({ x, y, 1, 1 });
                }
            }
        }
        CAPTURE(scale, ink.toString());
        REQUIRE(ink.getWidth() > ink.getHeight() * 1.5f);
        REQUIRE(std::abs(ink.getWidth() - 11.2f * scale) <= 1.5f);
        REQUIRE(std::abs(ink.getX() - (image.getWidth() - ink.getRight())) <= 1);
        const auto verticalOffset = ink.toFloat().getCentreY() - image.getHeight() * .5f;
        REQUIRE(std::abs(verticalOffset - scale) <= .5f);
    }
    const auto* viewport = dynamic_cast<Viewport*>(history->findChildWithID("branches"));
    REQUIRE(viewport);
    REQUIRE(restore->getY() >= viewport->getBottom());
    prompt(restore)->triggerButtonClick("Cancel");
    flush();
    REQUIRE(inspect()["revisions"].size() == 0);
    REQUIRE((int) session.project()["tempo"] == 112);

    SECTION("Restore appends the selected edit and leaves a working recovery point") {
        prompt(restore)->triggerButtonClick("Restore");
        flush();
        REQUIRE(panel);
        REQUIRE(panel->isVisible());
        REQUIRE((int) session.project()["tempo"] == 96);
        const auto revisions = inspect()["revisions"];
        REQUIRE(revisions.size() == 2);
        REQUIRE(revisions[1]["parent"] == revisions[0]["id"]);
        run(object({ { "type", "restoreVersion" }, { "revisionId", revisions[0]["id"] } }));
        REQUIRE((int) session.project()["tempo"] == 112);
    }
    SECTION("The variation starts from Before and Main keeps After") {
        auto* dialog = prompt(branch);
        dialog->getTextEditor("name")->setText("Slow");
        dialog->triggerButtonClick("Create");
        flush();
        REQUIRE(panel);
        REQUIRE(panel->isVisible());
        REQUIRE(inspect()["active"].toString() == "Slow");
        REQUIRE((int) session.project()["tempo"] == 96);
        run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
        REQUIRE((int) session.project()["tempo"] == 112);
    }
    SECTION("After can restore a previous edit as well") {
        REQUIRE(window.keyPressed(KeyPress('2')));
        REQUIRE(window.keyPressed(KeyPress(KeyPress::leftKey)));
        REQUIRE(restore->isEnabled());
        REQUIRE(branch->getBounds().getCentreX() == latest);
        prompt(restore)->triggerButtonClick("Restore");
        flush();
        REQUIRE((int) session.project()["tempo"] == 96);
    }
    SECTION("A stale confirmation cannot replace intervening work") {
        auto* dialog = prompt(restore);
        tempo(128);
        dialog->triggerButtonClick("Restore");
        flush();
        REQUIRE((int) session.project()["tempo"] == 128);
        REQUIRE(inspect()["revisions"].size() == 0);
    }
}

TEST_CASE_METHOD(HistoryFixture, "A variation may start at a saved version instead of the latest edit",
        "[daw][history][tree]") {
    tempo(105);
    const auto saved = run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    tempo(144);
    const auto branch = run(object({ { "type", "createVariation" }, { "name", "Alternate" },
            { "revisionId", saved["revisionId"] } }));
    REQUIRE((int) session.project()["tempo"] == 105);
    const auto revisions = inspect()["revisions"];
    REQUIRE(revisions.size() == 3);
    REQUIRE(revisions[2]["source"] == saved["revisionId"]);
    REQUIRE(revisions[2]["id"] == branch["revisionId"]);
    run(object({ { "type", "switchVariation" }, { "name", "Main" } }));
    REQUIRE((int) session.project()["tempo"] == 144);
}

TEST_CASE_METHOD(HistoryFixture, "The arrangement shows the auditioned placement without moving the live clip",
        "[daw][history][audition][ui]") {
    run(object({ { "type", "addTrack" }, { "trackId", "keys" }, { "name", "Keys" } }));
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "riff" },
            { "startBeat", 0 }, { "lengthBeats", 12 }, { "notes", Array<var> {
                    object({ { "beat", 0 }, { "duration", 2 }, { "pitch", 48 } }) } } }));
    // Keep both clip positions in the exposed arrangement at the minimum window width.
    run(object({ { "type", "moveClip" }, { "clipId", "riff" }, { "startBeat", 14 } }));
    const HistoryTimeline timeline(edits(), inspect());
    REQUIRE(timeline.points[timeline.current].icon == Icon::MoveClip);
    TemporaryFile theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(980, 660);
    window.setVisible(true);
    REQUIRE(window.keyPressed(KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    const auto arrangement = [&] { return window.createComponentSnapshot({ 0, 0, 980, 226 }); };
    const auto live = arrangement();
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(window.keyPressed(KeyPress('1')));
    const auto before = arrangement();
    REQUIRE((int) locate(session.transportProject(), "riff")["startBeat"] == 0);
    REQUIRE((int) locate(session.project(), "riff")["startBeat"] == 14);
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    capture("-move");
    // Compare the placement of the selected clip's tinted title, ignoring its texture.
    const auto titleInk = [](const Image& image, int x) {
        int pixels = 0;
        for (int y = 136; y < 149; ++y) {
            for (int i = x; i < x + 40; ++i) {
                const auto pixel = image.getPixelAt(i, y);
                pixels += pixel.getRed() > pixel.getBlue() + 50;
            }
        }
        return pixels;
    };
    REQUIRE(titleInk(before, 350) > 250);
    REQUIRE(titleInk(live, 350) == 0);
    REQUIRE(titleInk(before, 443) == 0);
    REQUIRE(titleInk(live, 443) > 250);
    REQUIRE(window.keyPressed(KeyPress('2')));
    REQUIRE(arrangement().getPixelAt(462, 142) == live.getPixelAt(462, 142));
    REQUIRE(window.keyPressed(KeyPress('1')));
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(arrangement().getPixelAt(462, 142) == live.getPixelAt(462, 142));

    for (int beat : { 24, 16 }) {
        run(object({ { "type", "undo" } }));
        run(object({ { "type", "moveClip" }, { "clipId", "riff" }, { "startBeat", beat } }));
    }
    const HistoryTimeline branches(edits(), inspect());
    StringArray labels;
    for (const auto& point : branches.points) {
        if (point.retainedLabel.isNotEmpty()) {
            labels.add(point.retainedLabel);
        }
    }
    REQUIRE(labels.joinIntoString(",") == "Undone edit 1,Undone edit 2");
    REQUIRE(branches.lanes == 3);
    window.setSize(1392, 872);
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    capture("-undone");
}

TEST_CASE_METHOD(HistoryFixture, "Long mixed histories survive variations, audition and restoring a checkpoint",
        "[daw][history][tree][stress]") {
    const bool light = GENERATE(false, true);
    TemporaryFile theme(".theme");
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    run(object({ { "type", "renameProject" }, { "name", "Night train" } }));
    for (auto id : { "Keys", "Bass" }) {
        run(object({ { "type", "addTrack" }, { "name", id }, { "trackId", id } }));
        run(object({ { "type", "createClip" }, { "trackId", id }, { "clipId", String(id) + "1" },
                { "name", "Verse" }, { "startBeat", 0 }, { "lengthBeats", 8 },
                { "notes", Array<var> { object({ { "beat", 0 }, { "duration", 2 }, { "pitch", 48 } }) } } }));
    }
    const auto notes = [&](const String& id, int count) {
        for (int i = 0; i < count; ++i) {
            run(object({ { "type", "editNotes" }, { "clipId", id },
                    { "edits", Array<var> { object({ { "index", 0 }, { "pitch", 50 + i % 36 } }) } } }));
        }
    };
    run(object({ { "type", "duplicateClip" }, { "clipId", "Keys1" }, { "newId", "Keys2" } }));
    notes("Keys1", 64);
    notes("Keys2", 32);
    notes("Bass1", 24);
    const auto log = edits()["entries"];
    const auto source = log[31]["id"];
    REQUIRE((bool) log[31]["keyframe"]);
    const auto initial = run(object({ { "type", "createVersion" }, { "name", "Sketch" } }));
    for (int i = 1; i <= 36; ++i) {
        run(object({ { "type", "setTrackGain" }, { "trackId", "Bass" }, { "gain", -i * .25 } }));
    }
    for (int i = 1; i <= 18; ++i) {
        run(object({ { "type", "setPan" }, { "trackId", "Bass" }, { "pan", i / 24. } }));
    }
    for (int i = 1; i <= 20; ++i) {
        run(object({ { "type", "moveClip" }, { "clipId", "Bass1" }, { "startBeat", i } }));
    }
    run(object({ { "type", "undo" } }));
    run(object({ { "type", "redo" } }));
    run(object({ { "type", "undo" } }));
    tempo(102);
    const auto controls = [](int value) { return Array<var> { controlEvent({ 1, value, 0. }, 0.) }; };
    run(object({ { "type", "createAutomationClip" }, { "trackId", "Keys" }, { "clipId", "cc" },
            { "startBeat", 0. }, { "lengthBeats", 8. }, { "cc", controls(20) } }));
    for (int i = 21; i <= 70; ++i) {
        run(object({ { "type", "setCCLane" }, { "clipId", "cc" }, { "cc", controls(i) } }));
    }
    const auto switchTo = [&](const String& name) {
        run(object({ { "type", "switchVariation" }, { "name", name } }));
        REQUIRE(inspect()["active"] == name);
    };
    for (int i = 1; i <= 3; ++i) {
        const String name = "Take " + String(i);
        run(object({ { "type", "createVariation" }, { "name", name }, { "editId", source } }));
        REQUIRE((int) locate(session.project(), "Keys1")["notes"][0]["pitch"] == 75);
        notes("Keys1", 40 + i);
        tempo(120 + i);
        run(object({ { "type", "createVersion" }, { "name", name + " mix" } }));
        switchTo("Main");
        REQUIRE((int) locate(session.project(), "Bass1")["startBeat"] == 19);
    }
    for (int i : { 2, 1, 3 }) {
        switchTo("Take " + String(i));
        REQUIRE((int) session.project()["tempo"] == 120 + i);
        REQUIRE((int) locate(session.project(), "Keys2")["notes"][0]["pitch"] == 53 + i);
        notes("Bass1", 12);
    }
    switchTo("Main");
    notes("Keys1", 72);
    const auto entries = edits()["entries"];
    REQUIRE(entries.size() > 320);
    const auto tip = entries.getArray()->getLast()["id"];
    const auto path = file.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    run(object({ { "type", "openProject" }, { "path", path } }));
    REQUIRE(JSONUtils::deepEqual(edits()["entries"], entries));
    const HistoryTimeline reopened(run(object({ { "type", "inspectEditHistory" }, { "review", true } })), inspect());
    int forks = 0;
    std::vector<int> runs;
    for (int i = 0; i < (int) reopened.points.size(); ++i) {
        const auto& point = reopened.points[i];
        if (point.fork) {
            REQUIRE(reopened.points[point.parent].id == source.toString());
            ++forks;
        }
        if (!point.run.isEmpty() && i == point.run.getStart()) {
            runs.push_back(point.run.getLength());
        }
    }
    REQUIRE(forks == 3);
    // The branch source splits 96 edits to one linked pattern. The next
    // 24 use a different pattern with the very same display name.
    REQUIRE(runs == std::vector<int> { 26, 70, 24, 36, 18, 19, 50, 72 });
    const auto pitch = [](Tree project) { return (int) locate(project, "Keys1")["notes"][0]["pitch"]; };
    REQUIRE(pitch(session.project()) == 85);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1392, 872);
    window.setVisible(true);
    REQUIRE(window.keyPressed(KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    EditHistory* history = nullptr;
    for (auto* child : window.getChildren()) {
        if (auto* panel = dynamic_cast<NoteReview*>(child)) {
            for (auto* component : panel->getChildren()) {
                if (auto* tree = dynamic_cast<EditHistory*>(component)) {
                    history = tree;
                }
            }
        }
    }
    REQUIRE(history);
    auto* viewport = dynamic_cast<Viewport*>(history->findChildWithID("branches"));
    REQUIRE(viewport);
    const auto capture = [&](const String& suffix) {
        if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
            path = path.replace(".png", suffix + (light ? "-mesa.png" : ".png"));
            REQUIRE((bool) run(object({ { "type", "screenshot" }, { "path", path } })));
        }
    };
    REQUIRE(history->target(false).point.id == tip.toString());
    REQUIRE(history->target(false).point.run.getLength() == 72);
    const auto previous = entries[entries.size() - 73]["id"].toString();
    REQUIRE(history->target(true).point.id == previous);
    auto* canvas = viewport->getViewedComponent();
    REQUIRE(canvas);
    const int folded = canvas->getHeight();
    capture("-long");
    window.setSize(1560, 928);
    capture("-wide");
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_TREE", {}); path.isNotEmpty()) {
        const auto image = history->createComponentSnapshot(history->getLocalBounds(), true, 2.f);
        File output(path.replace(".png", light ? "-detail-mesa.png" : "-detail.png"));
        output.deleteFile();
        FileOutputStream stream(output);
        REQUIRE(PNGImageFormat().writeImageToStream(image, stream));
    }
    window.setSize(1392, 872);
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(pitch(session.transportProject()) == 85);
    REQUIRE(window.keyPressed(KeyPress('1')));
    REQUIRE(pitch(session.transportProject()) == 81);
    REQUIRE(window.keyPressed(KeyPress('2')));

    // The count has its own target so the row can be inspected without expanding it.
    const auto click = [&](String tipText) {
        const auto time = Time::getCurrentTime();
        const Point<float> pos(122.f, 16.f);
        REQUIRE(viewport->getViewArea().contains(pos.roundToInt()));
        const MouseEvent event(Desktop::getInstance().getMainMouseSource(), pos, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, time, pos, time, 1, false);
        canvas->mouseMove(event);
        REQUIRE(dynamic_cast<TooltipClient*>(canvas)->getTooltip() == tipText);
        canvas->mouseDown(event);
        canvas->mouseUp(event);
    };
    click("Expand 72 edits");
    REQUIRE(canvas->getHeight() == folded + 71 * 32);
    REQUIRE(history->target(true).point.id == entries[entries.size() - 2]["id"].toString());
    REQUIRE(window.keyPressed(KeyPress('1')));
    REQUIRE(pitch(session.transportProject()) == 84);
    const auto& pitchEdit = history->target(false).point;
    REQUIRE(pitchEdit.caption() == "Edit note pitch");
    REQUIRE(pitchEdit.changeFrom(pitchEdit) == String::fromUTF8("C5 → C#5"));
    REQUIRE(window.keyPressed(KeyPress('2')));
    capture("-open");
    for (int i = 70; i >= 0; --i) {
        REQUIRE(window.keyPressed(KeyPress(KeyPress::leftKey)));
        REQUIRE(history->target(false).point.id == entries[entries.size() - 72 + i]["id"].toString());
        REQUIRE(pitch(session.transportProject()) == 50 + i % 36);
    }
    REQUIRE(history->target(true).point.id == previous);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::returnKey)));
    REQUIRE(canvas->getHeight() == folded);
    REQUIRE(history->target(false).point.id == tip.toString());
    REQUIRE(pitch(session.transportProject()) == 85);
    window.setSize(980, 660);
    capture("-compact");
    click("Expand 72 edits");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(history->target(true).point.id == entries[entries.size() - 3]["id"].toString());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::upKey)));
    click("Collapse edits");
    for (auto* child : history->getChildren()) {
        if (auto* button = dynamic_cast<Button*>(child); button && button->getButtonText() == "Go to current") {
            button->onClick();
        }
    }
    REQUIRE(history->target(true).point.id == previous);
    REQUIRE(window.keyPressed(KeyPress('A')));
    REQUIRE(pitch(session.project()) == 85);
    REQUIRE(JSONUtils::deepEqual(entries, edits()["entries"]));

    notes("Keys2", 1);
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    REQUIRE(history->target(false).point.run.getLength() == 73);
    REQUIRE(history->target(true).point.id == previous);
    REQUIRE(pitch(session.project()) == 50);
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    REQUIRE(history->target(false).point.id == tip.toString());
    REQUIRE(history->target(false).point.run.getLength() == 73);
    REQUIRE(history->target(true).point.id == entries[entries.size() - 2]["id"].toString());
    REQUIRE(pitch(session.project()) == 85);
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    REQUIRE(history->target(false).point.run.getLength() == 73);
    REQUIRE(history->target(true).point.id == tip.toString());
    REQUIRE(pitch(session.project()) == 50);
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    REQUIRE(history->target(false).point.id == tip.toString());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    const auto restore = run(object({ { "type", "restoreVersion" }, { "revisionId", initial["revisionId"] } }));
    REQUIRE((int) locate(session.project(), "Bass1")["startBeat"] == 0);
    run(object({ { "type", "restoreVersion" }, { "revisionId", restore["checkpoint"] } }));
    REQUIRE(pitch(session.project()) == 85);
    REQUIRE((int) locate(session.project(), "Bass1")["startBeat"] == 19);
}

TEST_CASE_METHOD(HistoryFixture, "History groups by stable target and property across journal frames",
        "[daw][history][tree][stress]") {
    for (auto id : { "a", "b" }) {
        run(object({ { "type", "addTrack" }, { "name", "Keys" }, { "trackId", id } }));
    }
    const auto gain = [](const String& id, int i) {
        return object({ { "type", "setTrackGain" }, { "trackId", id }, { "gain", -.1 * i } });
    };
    for (int i = 1; i <= 70; ++i) {
        run(gain("a", i));
    }
    for (int i = 1; i <= 5; ++i) {
        run(gain("b", i));
    }
    for (int i = 1; i <= 6; ++i) {
        run(object({ { "type", "setPan" }, { "trackId", "b" }, { "pan", i * .1 } }));
    }
    for (int i = 1; i <= 5; ++i) {
        run(object({ { "type", "batch" }, { "commands", Array<var> { gain("a", i), gain("b", i) } } }));
    }
    run(object({ { "type", "undo" } }));
    run(object({ { "type", "redo" } }));
    const auto original = edits();
    const auto timeline = [&] {
        return HistoryTimeline(run(object({ { "type", "inspectEditHistory" }, { "review", true } })), inspect());
    };
    const auto check = [](const HistoryTimeline& history) {
        for (int i = 3; i <= 72; ++i) {
            REQUIRE(history.points[i].run == Range<int>(3, 73));
        }
        REQUIRE(history.points[73].run == Range<int>(73, 78));
        REQUIRE(history.points[78].run == Range<int>(78, 84));
        for (int i = 84; i <= history.current; ++i) {
            REQUIRE(history.points[i].run.isEmpty());
        }
    };
    check(timeline());
    check(timeline());
    REQUIRE(JSONUtils::deepEqual(original, edits()));
}
