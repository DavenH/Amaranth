#include <catch2/catch_test_macros.hpp>

#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "UI/PatternPlaybackSchedule.h"
#include "Graph/PatternLibrary.h"

using namespace CycleV2;
using namespace juce;

TEST_CASE("Pattern IDs round trip without embedding MIDI events",
        "[cycle-v2][pattern][serialization]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::GlobalOutput, "output", {}));
    PresetPresentation presentation;
    presentation.patternId = "factory-basic-sustained";
    PresetMidiSequence legacy;
    legacy.notes.push_back({ 60, 90, 0.0, 0.5 });
    presentation.sequence = legacy;
    const String json = GraphSerializer().toJsonString(graph, presentation);
    const auto loaded = GraphSerializer().loadJsonString(json);
    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.presentation.patternId == presentation.patternId);
    REQUIRE_FALSE(loaded.presentation.sequence.has_value());
    REQUIRE(json.contains("patternId"));
    REQUIRE_FALSE(json.contains("\"sequence\""));
}

TEST_CASE("Pattern library validates and updates a stable user ID",
        "[cycle-v2][pattern][library]") {
    const File temporary = File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-pattern-test-" + Uuid().toString());
    const File factory = temporary.getChildFile("factory");
    const File user = temporary.getChildFile("user");
    REQUIRE(factory.createDirectory().wasOk());
    PatternLibrary library(factory, user);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 6.0;
    phrase.notes.push_back({ 55, 72, 0.0, 1.0 });
    phrase.controls.push_back({ 1, 95, 2.0 });
    const String id = library.newUserId();
    const auto created = library.saveUserPattern(id, "Jazz Phrase", phrase,
            "Keys", { "Keys", "Chords" });
    REQUIRE(created.has_value());
    REQUIRE(created->name == "Jazz Phrase");
    REQUIRE(created->sequence.controls.size() == 1);
    REQUIRE(created->tag == "Keys");
    REQUIRE(created->tags.contains("Keys"));
    REQUIRE(created->tags.contains("Chords"));

    phrase.notes[0].velocity = 109;
    const auto updated = library.saveUserPattern(id, "Jazz Phrase", phrase);
    REQUIRE(updated.has_value());
    library.reload();
    REQUIRE(library.records().size() == 1);
    REQUIRE(library.find(id)->sequence.notes[0].velocity == 109);
    REQUIRE(library.find(id)->tag == "Keys");
    REQUIRE(library.find(id)->tags.contains("Keys"));
    REQUIRE(library.find(id)->tags.contains("Chords"));

    const auto renamed = library.renameUserPattern(id, "Blue Keys");
    REQUIRE(renamed.has_value());
    REQUIRE(renamed->id == id);
    REQUIRE(renamed->name == "Blue Keys");
    REQUIRE(renamed->sequence.notes[0].velocity == 109);
    REQUIRE(renamed->tags.contains("Chords"));
    library.reload();
    REQUIRE(library.find(id)->name == "Blue Keys");

    user.getChildFile("invalid.cyclepattern").replaceWithText("{ bad json");
    library.reload();
    REQUIRE(library.records().size() == 1);
    REQUIRE_FALSE(library.renameUserPattern("missing", "Unknown").has_value());
    REQUIRE_FALSE(library.deleteUserPattern("missing"));
    REQUIRE(library.deleteUserPattern(id));
    REQUIRE(library.find(id) == nullptr);
    REQUIRE_FALSE(user.getChildFile(id + ".cyclepattern").existsAsFile());
    REQUIRE(temporary.deleteRecursively());
}

TEST_CASE("The audition picker keeps distinct gestures while preset-only phrases still resolve",
        "[cycle-v2][pattern][audition-picker]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
    PatternLibrary library(content.getChildFile("patterns"), {});
    StringArray choices;
    int gestures = 0;
    for (const auto& record : library.records()) {
        if (!record.isAuditionChoice()) {
            REQUIRE(library.find(record.id) == &record);
            continue;
        }
        REQUIRE_FALSE(choices.contains(record.name, true));
        choices.add(record.name);
        if (record.sequence.notes.size() == 1) {
            const auto& controls = record.sequence.controls;
            REQUIRE_FALSE(controls.empty());
            REQUIRE(std::any_of(controls.begin(), controls.end(), [&](const auto& cc) {
                return cc.controller == 1 && cc.value != controls.front().value;
            }));
            ++gestures;
        }
    }
    REQUIRE(gestures == 3);
    REQUIRE(choices.size() == 35);
  #endif
}

TEST_CASE("Factory preset references resolve through the curated pattern library",
        "[cycle-v2][pattern][factory]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
    PatternLibrary library(content.getChildFile("patterns"), {});
    REQUIRE(library.records().size() >= 6);
    REQUIRE(library.find("factory-sax-blue-hour") != nullptr);
    REQUIRE(library.find("factory-sax-blue-hour")->id == "factory-basic-sustained");
    REQUIRE(library.find("factory-acid-turn")->id == "factory-basic-bass");
    REQUIRE(library.find("factory-skyward-arc")->id == "factory-basic-lead");
    REQUIRE(library.find("factory-suspended-cloud")->id == "factory-basic-pad");
    REQUIRE(library.find("factory-swing-comp")->id == "factory-basic-keys");
    REQUIRE(library.find("factory-tom-steps")->id == "factory-basic-rhythm");
    REQUIRE_FALSE(library.renameUserPattern(
            "factory-basic-rhythm", "Renamed").has_value());
    REQUIRE_FALSE(library.deleteUserPattern("factory-basic-rhythm"));
    int curatedCount = 0;
    StringArray referencedIds;
    int references = 0;
    for (const auto& file : content.getChildFile("presets").findChildFiles(
            File::findFiles, false, "*.cyclegraph")) {
        INFO(file.getFileName());
        const var root = JSON::parse(file);
        const auto* object = root.getDynamicObject();
        REQUIRE(object != nullptr);
        const auto presentation = PresetPresentationCodec::readMetadataJSON(
                object->getProperty("presetPresentation")).presentation;
        if (presentation.patternId.startsWith("factory-")) {
            REQUIRE(library.find(presentation.patternId) != nullptr);
            REQUIRE_FALSE(presentation.sequence.has_value());
        }
        if (library.find(presentation.patternId) != nullptr) {
            referencedIds.addIfNotAlreadyThere(presentation.patternId);
            ++references;
        }
        REQUIRE_FALSE(presentation.tags.isEmpty());
    }
    REQUIRE(references > 0);
    for (const auto& record : library.records()) {
        if (record.id.startsWith("factory-basic-")) {
            REQUIRE(record.tag.isNotEmpty());
            REQUIRE_FALSE(record.tags.isEmpty());
            REQUIRE(record.sequence.notes.size() >= 4);
            ++curatedCount;
        } else if (!record.id.startsWith("factory-midi-")) {
            REQUIRE(referencedIds.contains(record.id));
        }
    }
    REQUIRE(curatedCount == 6);
  #endif
}

TEST_CASE("Factory MIDI patterns include every playable performance and fit the playback queue",
        "[cycle-v2][pattern][factory][midi-import]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
    PatternLibrary library(content.getChildFile("patterns"), {});
    StringArray midiIds;
    for (const auto& file : content.getChildFile("midi").findChildFiles(
            File::findFiles, false, "*.mid")) {
        INFO(file.getFileName().toStdString());
        FileInputStream input(file);
        MidiFile midi;
        REQUIRE(midi.readFrom(input, false));
        size_t notes = 0;
        size_t controls = 0;
        for (int track = 0; track < midi.getNumTracks(); ++track) {
            for (const auto* event : *midi.getTrack(track)) {
                notes += event->message.isNoteOn();
                controls += event->message.isController();
            }
        }
        const auto id = "factory-midi-" + file.getFileNameWithoutExtension();
        const auto* pattern = library.find(id);
        if (notes == 0) {
            REQUIRE(pattern == nullptr);
            continue;
        }
        REQUIRE(pattern != nullptr);
        REQUIRE(pattern->factory);
        REQUIRE_FALSE(pattern->tags.isEmpty());
        REQUIRE(pattern->sequence.notes.size() == notes);
        REQUIRE(pattern->sequence.controls.size() == controls);
        String error;
        const auto schedule = PatternPlaybackSchedule::expand(pattern->sequence, error);
        INFO(error.toStdString());
        REQUIRE(schedule.has_value());
        size_t scheduledNotes = 0;
        for (const auto& event : *schedule) {
            scheduledNotes += event.message.isNoteOn();
        }
        REQUIRE(scheduledNotes == notes);
        midiIds.add(id);
    }
    REQUIRE_FALSE(midiIds.isEmpty());
    for (const auto& record : library.records()) {
        if (record.id.startsWith("factory-midi-")) {
            REQUIRE(midiIds.contains(record.id));
        }
    }
  #endif
}

TEST_CASE("Pattern storage counts both note edges against the MIDI queue",
        "[cycle-v2][pattern][serialization]") {
    PresetMidiSequence phrase;
    phrase.notes.resize(RealtimeMidiEventQueue::capacity / 2 - 1);
    phrase.controls = {{ 1, 0, 0.0 }, { 2, 0, 0.0 }};
    const auto roundTrip = [&phrase] {
        return PresetPresentationCodec::readSequenceJSON(
                PresetPresentationCodec::writeSequenceJSON(phrase));
    };
    REQUIRE(roundTrip().has_value());
    REQUIRE_FALSE(phrase.canAddNote());
    REQUIRE_FALSE(phrase.canAddControl());
    phrase.controls.push_back({ 3, 0, 0.0 });
    REQUIRE_FALSE(roundTrip().has_value());
    phrase.controls.clear();
    phrase.notes.emplace_back();
    REQUIRE(roundTrip().has_value());
    phrase.notes.emplace_back();
    REQUIRE_FALSE(roundTrip().has_value());
    phrase.notes.clear();
    phrase.controls.resize(513);
    REQUIRE_FALSE(roundTrip().has_value());
}
