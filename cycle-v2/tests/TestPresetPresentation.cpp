#include <limits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <UI/Panels/TimeSurfaceStyles.h>

#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphDocument.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Graph/PresetPresentation.h"

using namespace CycleV2;
using namespace juce;

namespace {

PresetPreviewImage jpegPreview() {
    Image image(Image::RGB, 16, 9, true);
    Graphics graphics(image);
    graphics.fillAll(Colour(0xff16212b));
    graphics.setColour(Colour(0xff43c7d0));
    graphics.drawLine(0.f, 8.f, 15.f, 1.f, 2.f);

    MemoryOutputStream encoded;
    JPEGImageFormat().writeImageToStream(image, encoded);
    return { encoded.getMemoryBlock(), 16, 9, PresetPreviewView::Spectrum };
}

NodeGraph graphWithOutput() {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::GlobalOutput, "output", {}));
    return graph;
}

}

TEST_CASE("Preset presentation round trips outside graph state",
        "[cycle-v2][preset][presentation][serialization]") {
    PresetPresentation presentation;
    presentation.author = "Daven";
    presentation.pack = "Factory";
    presentation.description = "A bright moving sound";
    presentation.tags = { "acid", "lead" };
    presentation.rating = 4;
    presentation.preview = jpegPreview();
    PresetMidiSequence sequence;
    sequence.durationSeconds = 4.0;
    sequence.notes.push_back({ 60, 96, 0.0, 1.25 });
    sequence.notes.push_back({ 67, 80, 1.5, 0.5 });
    sequence.controls.push_back({ 1, 92, 1.0 });
    presentation.sequence = sequence;

    const String json = GraphSerializer().toJsonString(graphWithOutput(), presentation);
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(json);

    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.presentation.author == "Daven");
    REQUIRE(loaded.presentation.pack == "Factory");
    REQUIRE(loaded.presentation.tags == StringArray { "acid", "lead" });
    REQUIRE(loaded.presentation.rating == 4);
    REQUIRE(loaded.presentation.preview.has_value());
    REQUIRE(loaded.presentation.preview->jpegData == presentation.preview->jpegData);
    REQUIRE(loaded.presentation.sequence.has_value());
    REQUIRE(loaded.presentation.sequence->notes.size() == 2);
    REQUIRE(loaded.presentation.sequence->notes[0].durationSeconds == 1.25);
    REQUIRE(loaded.presentation.sequence->controls.size() == 1);
    REQUIRE(loaded.presentation.sequence->controls[0].value == 92);
}

TEST_CASE("Preset MIDI changes are dirty presentation edits without graph publication",
        "[cycle-v2][preset][sequence]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto graphRevision = document.revision();
    PresetMidiSequence phrase;
    phrase.notes.push_back({ 36, 100, 0.0, 0.4 });
    REQUIRE(commands.setPresetSequence(phrase));
    REQUIRE(document.isDirty());
    REQUIRE(document.revision() == graphRevision);
    REQUIRE_FALSE(document.canUndo());
    REQUIRE(document.presentation().sequence->notes[0].pitch == 36);
}

TEST_CASE("Comparison Spy pins follow preset presentation without graph edits",
        "[cycle-v2][preset][comparison]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto graphRevision = document.revision();

    REQUIRE(commands.pinComparisonSpy("default-output"));
    REQUIRE_FALSE(commands.pinComparisonSpy("default-output"));
    REQUIRE_FALSE(commands.pinComparisonSpy("missing-probe"));
    REQUIRE(document.presentation().comparisonSpyPins
            == std::vector<String> { "default-output" });
    REQUIRE(document.revision() == graphRevision);
    REQUIRE(document.isDirty());
    REQUIRE_FALSE(document.canUndo());

    const auto saved = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(saved.succeeded());
    REQUIRE(saved.presentation.comparisonSpyPins
            == std::vector<String> { "default-output" });
    REQUIRE(commands.unpinComparisonSpy("default-output"));
    REQUIRE_FALSE(commands.unpinComparisonSpy("default-output"));
    REQUIRE(document.presentation().comparisonSpyPins.empty());
}

TEST_CASE("Ordered Spy pins switch with presets and retain disconnected probes",
        "[cycle-v2][preset][comparison]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", {}));
    graph.addEdge({ "wave", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 0, 0.5f).succeeded());
    const String probeId = graph.getSignalProbes().front().id;
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    const String unpinnedPreset = document.toJson();

    REQUIRE(commands.pinComparisonSpy(probeId));
    REQUIRE(commands.pinComparisonSpy("default-output"));
    const String pinnedPreset = document.toJson();
    REQUIRE(document.presentation().comparisonSpyPins
            == std::vector<String> { probeId, "default-output" });

    REQUIRE(document.loadJson(unpinnedPreset, false));
    REQUIRE(document.presentation().comparisonSpyPins.empty());
    REQUIRE(document.loadJson(pinnedPreset, false));
    REQUIRE(document.presentation().comparisonSpyPins
            == std::vector<String> { probeId, "default-output" });
    REQUIRE(commands.removeEdgeAt(0).succeeded());
    REQUIRE(document.presentation().comparisonSpyPins
            == std::vector<String> { probeId, "default-output" });
    REQUIRE(document.graph().findSignalProbe(probeId) != nullptr);
}

TEST_CASE("Connected Trimesh output creates one graph probe before it is pinned",
        "[cycle-v2][preset][comparison]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
    graph.addEdge({ "mesh", "out", "add", "right",
            PortDomain::ControlSignal, ConnectionKind::Signal });
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    const auto beforeProbe = document.revision();

    REQUIRE(commands.toggleSignalProbe(0, 0.5f).succeeded());
    REQUIRE(document.graph().getSignalProbes().size() == 1);
    const String probeId = document.graph().getSignalProbes().front().id;
    REQUIRE(document.revision() != beforeProbe);
    const auto beforePin = document.revision();
    REQUIRE(commands.pinComparisonSpy(probeId));
    REQUIRE(document.revision() == beforePin);
    REQUIRE(document.graph().getSignalProbes().size() == 1);
    REQUIRE_FALSE(commands.pinComparisonSpy(probeId));
    REQUIRE(document.graph().getSignalProbes().size() == 1);
    REQUIRE(document.presentation().comparisonSpyPins
            == std::vector<String> { probeId });
}

TEST_CASE("Editing loaded preset tags keeps the graph and later saves in sync",
        "[cycle-v2][preset][tags]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    REQUIRE(commands.setPresetTags({ "Brass", "Sustained" }));
    REQUIRE(document.presentation().tags == StringArray { "Brass", "Sustained" });
    REQUIRE(document.revision() == revision);
    REQUIRE(document.isDirty());
    REQUIRE_FALSE(document.canUndo());
    const auto saved = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(saved.succeeded());
    REQUIRE(saved.presentation.tags == document.presentation().tags);
    REQUIRE(commands.setPresetTags({}));
    const auto cleared = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(cleared.succeeded());
    REQUIRE(cleared.presentation.tagsSpecified);
    REQUIRE(cleared.presentation.tags.isEmpty());
    REQUIRE_FALSE(commands.setPresetTags({}));
}

TEST_CASE("Renaming an open preset retains its title on the next graph save",
        "[cycle-v2][preset][title]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    REQUIRE(commands.setPresetTitle("Copper Horn"));
    REQUIRE(document.presentation().title == "Copper Horn");
    REQUIRE(document.revision() == revision);
    REQUIRE(document.isDirty());
    REQUIRE_FALSE(document.canUndo());
    const auto saved = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(saved.succeeded());
    REQUIRE(saved.presentation.title == "Copper Horn");
}

TEST_CASE("Invalid preset MIDI is ignored without rejecting the graph",
        "[cycle-v2][preset][sequence][serialization]") {
    var encoded = GraphSerializer().writeJSON(graphWithOutput());
    auto presentation = std::make_unique<DynamicObject>();
    presentation->setProperty("version", 1);
    auto sequence = std::make_unique<DynamicObject>();
    sequence->setProperty("durationSeconds", 4.0);
    auto note = std::make_unique<DynamicObject>();
    note->setProperty("pitch", 200);
    note->setProperty("velocity", 100);
    note->setProperty("startSeconds", 0.0);
    note->setProperty("durationSeconds", 1.0);
    Array<var> notes;
    notes.add(var(note.release()));
    sequence->setProperty("notes", notes);
    presentation->setProperty("sequence", var(sequence.release()));
    encoded.getDynamicObject()->setProperty(
            "presetPresentation", var(presentation.release()));

    const GraphLoadResult loaded = GraphSerializer().loadJsonString(JSON::toString(encoded));
    REQUIRE(loaded.succeeded());
    REQUIRE_FALSE(loaded.presentation.sequence.has_value());
    REQUIRE(loaded.presentationWarning.isNotEmpty());
}

TEST_CASE("Preset sequence codec rejects missing and coerced MIDI values before publication",
        "[cycle-v2][preset][sequence][validation]") {
    const auto encoded = [] {
        PresetMidiSequence sequence;
        sequence.notes.push_back({ 60, 96, 0.0, 1.0 });
        sequence.controls.push_back({ 11, 100, .5 });
        return PresetPresentationCodec::writeSequenceJSON(sequence);
    };
    for (const String& field : { String("pitch"), String("velocity"),
            String("startSeconds"), String("durationSeconds") }) {
        var value = encoded();
        value.getProperty("notes", {}).getArray()->getReference(0).getDynamicObject()->removeProperty(field);
        INFO("Missing note field " << field);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
    }
    for (const String& field : { String("controller"), String("value"), String("timeSeconds") }) {
        var value = encoded();
        value.getProperty("controls", {}).getArray()->getReference(0).getDynamicObject()->removeProperty(field);
        INFO("Missing controller field " << field);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
    }
    for (const var& invalid : { var("60"), var(true), var(60.5),
            var(std::numeric_limits<double>::infinity()), var(1e200) }) {
        var noteValue = encoded();
        noteValue.getProperty("notes", {}).getArray()->getReference(0).getDynamicObject()->setProperty("pitch", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(noteValue).has_value());
        var controlValue = encoded();
        controlValue.getProperty("controls", {}).getArray()->getReference(0).getDynamicObject()->setProperty("controller", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(controlValue).has_value());
    }
    for (const var& invalid : { var("4"), var(false), var(std::numeric_limits<double>::quiet_NaN()) }) {
        var value = encoded();
        value.getDynamicObject()->setProperty("durationSeconds", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
        value = encoded();
        value.getProperty("notes", {}).getArray()->getReference(0).getDynamicObject()->setProperty("startSeconds", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
        value = encoded();
        value.getProperty("controls", {}).getArray()->getReference(0).getDynamicObject()->setProperty("timeSeconds", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
    }
    for (const String& field : { String("notes"), String("controls") }) {
        for (const var& malformed : { var(), var("not an array"), var(1) }) {
            var value = encoded();
            value.getDynamicObject()->setProperty(field, malformed);
            REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(value).has_value());
        }
    }
    var withoutControls = encoded();
    withoutControls.getDynamicObject()->removeProperty("controls");
    const auto parsed = PresetPresentationCodec::readSequenceJSON(withoutControls);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->controls.empty());
    REQUIRE(parsed->notes.front().pitch == 60);
}

TEST_CASE("Factory embedded and library sequences retain their canonical numeric round trip",
        "[cycle-v2][preset][sequence][factory][serialization]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(String(CYCLE_V2_SOURCE_DIR)).getChildFile("content");
    auto files = content.getChildFile("presets").findChildFiles(File::findFiles, true, "*.cyclegraph");
    files.addArray(content.getChildFile("patterns").findChildFiles(File::findFiles, true, "*.cyclepattern"));
    int checked = 0;
    for (const File& file : files) {
        const var document = JSON::parse(file.loadFileAsString());
        const var sequence = file.hasFileExtension("cyclepattern")
                ? document.getProperty("sequence", {})
                : document.getProperty("presetPresentation", {}).getProperty("sequence", {});
        if (sequence.isVoid()) {
            continue;
        }
        INFO(file.getFileName());
        const auto parsed = PresetPresentationCodec::readSequenceJSON(sequence);
        REQUIRE(parsed.has_value());
        const var first = PresetPresentationCodec::writeSequenceJSON(*parsed);
        const auto restored = PresetPresentationCodec::readSequenceJSON(first);
        REQUIRE(restored.has_value());
        REQUIRE(JSON::toString(PresetPresentationCodec::writeSequenceJSON(*restored)) == JSON::toString(first));
        ++checked;
    }
    REQUIRE(checked > 0);
#endif
}

TEST_CASE("An audition pitch persists without key scaling or graph revisions",
        "[cycle-v2][preset][audition-note]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    const int pitch = GENERATE(0, 38, 127);
    REQUIRE_FALSE(commands.setAuditionNote(-1));
    REQUIRE_FALSE(commands.setAuditionNote(128));
    REQUIRE(commands.setAuditionNote(pitch));
    REQUIRE_FALSE(commands.setAuditionNote(pitch));
    REQUIRE(document.isDirty());
    REQUIRE_FALSE(document.canUndo());
    REQUIRE(document.revision() == revision);
    GraphDocument loaded(graphWithOutput());
    REQUIRE(loaded.loadJson(document.toJson(), false));
    REQUIRE(loaded.presentation().auditionNote == pitch);
}

TEST_CASE("Time surface styles belong to each preset without changing graph or audio revisions",
        "[cycle-v2][preset][surface-program]") {
    const String savedStyle = GENERATE("icy-hot", "icy-hot-raw");
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    const auto graphJson = GraphSerializer().toJsonString(document.graph());
    const auto oldPreset = document.toJson();
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(commands.setTimeSurfaceStyle("bullion"));
    REQUIRE(document.isDirty());
    REQUIRE(document.revision() == revision);
    REQUIRE(GraphSerializer().toJsonString(document.graph()) == graphJson);
    REQUIRE_FALSE(document.canUndo());
    const auto bullion = document.toJson();
    REQUIRE(commands.setTimeSurfaceStyle("recipe-19"));
    REQUIRE(document.loadJson(bullion, false));
    REQUIRE(document.presentation().timeSurfaceStyle == "bullion");
    REQUIRE(document.loadJson(oldPreset, false));
    REQUIRE(TimeSurfaceStyles::fromId(document.presentation().timeSurfaceStyle)
            == ScalarSurfaceTimeStyle::IcyHotRaw);

    const File temporary = File::getSpecialLocation(File::tempDirectory)
            .getNonexistentChildFile("surface-style-preset", ".cyclegraph");
    REQUIRE(commands.setTimeSurfaceStyle(savedStyle));
    REQUIRE(document.save(temporary));
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(commands.setTimeSurfaceStyle("recipe-15"));
    REQUIRE(document.load(temporary));
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(document.presentation().timeSurfaceStyle == savedStyle);
    REQUIRE(commands.addNode(NodeKind::WaveSource, { 30.f, 40.f }).succeeded());
    REQUIRE(commands.setTimeSurfaceStyle("bullion"));
    REQUIRE(document.undo());
    REQUIRE(document.isDirty());
    REQUIRE(document.presentation().timeSurfaceStyle == "bullion");
    REQUIRE(temporary.deleteFile());
}

TEST_CASE("Bipolar spectral surface styles persist independently of the audio graph",
        "[cycle-v2][preset][surface-program]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    const auto graphJson = GraphSerializer().toJsonString(document.graph());
    const auto original = document.toJson();

    REQUIRE(commands.setBipolarSpectralSurfaceStyle("icy-hot"));
    REQUIRE(document.isDirty());
    REQUIRE(document.revision() == revision);
    REQUIRE(GraphSerializer().toJsonString(document.graph()) == graphJson);
    REQUIRE_FALSE(document.canUndo());
    REQUIRE(document.presentation().timeSurfaceStyle.isEmpty());

    const File temporary = File::getSpecialLocation(File::tempDirectory)
            .getNonexistentChildFile("spectral-surface-style-preset", ".cyclegraph");
    REQUIRE(document.save(temporary));
    REQUIRE(commands.setBipolarSpectralSurfaceStyle("greyscale"));
    REQUIRE(document.load(temporary));
    REQUIRE(document.presentation().bipolarSpectralSurfaceStyle == "icy-hot");
    REQUIRE(document.loadJson(original, false));
    REQUIRE(document.presentation().bipolarSpectralSurfaceStyle.isEmpty());
    REQUIRE(temporary.deleteFile());
}

TEST_CASE("Malformed optional preset preview does not invalidate its graph",
        "[cycle-v2][preset][presentation][serialization]") {
    var encoded = GraphSerializer().writeJSON(graphWithOutput());
    auto presentation = std::make_unique<DynamicObject>();
    presentation->setProperty("version", 1);
    auto preview = std::make_unique<DynamicObject>();
    preview->setProperty("mediaType", "image/jpeg");
    preview->setProperty("width", 320);
    preview->setProperty("height", 180);
    preview->setProperty("view", "spectrum");
    preview->setProperty("data", "not jpeg data");
    presentation->setProperty("preview", var(preview.release()));
    encoded.getDynamicObject()->setProperty(
            "presetPresentation",
            var(presentation.release()));

    const GraphLoadResult loaded = GraphSerializer().readJSON(encoded);

    REQUIRE(loaded.succeeded());
    REQUIRE_FALSE(loaded.presentation.preview.has_value());
    REQUIRE(loaded.presentationWarning.isNotEmpty());
}

TEST_CASE("Preset metadata can be read without decoding its preview",
        "[cycle-v2][preset][presentation][metadata]") {
    PresetPresentation presentation;
    presentation.author = "Daven";
    presentation.tags = { "acid" };
    presentation.preview = jpegPreview();

    const auto decoded = PresetPresentationCodec::readMetadataJSON(
            PresetPresentationCodec::writeJSON(presentation));

    REQUIRE(decoded.presentation.author == "Daven");
    REQUIRE(decoded.presentation.tags == StringArray { "acid" });
    REQUIRE_FALSE(decoded.presentation.preview.has_value());
    REQUIRE(decoded.warning.isEmpty());
}

TEST_CASE("Graph document preserves preset presentation through graph history",
        "[cycle-v2][preset][presentation][document]") {
    GraphDocument document(graphWithOutput());
    PresetPresentation presentation;
    presentation.preview = jpegPreview();
    document.setPresentation(presentation);

    NodeGraph before = document.graph();
    NodeGraph changed = before;
    changed.addNode(GraphNodeFactory().createNode(NodeKind::GlobalInput, "global", {}));
    document.recordExternalChange(std::move(before));

    REQUIRE(document.undo());
    REQUIRE(document.presentation().preview.has_value());
    REQUIRE(document.redo());
    REQUIRE(document.presentation().preview.has_value());

    const GraphLoadResult saved = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(saved.presentation.preview.has_value());
}

TEST_CASE("Spy release positions persist as presentation edits without graph publication",
        "[cycle-v2][preset][release-audition]") {
    auto graph = graphWithOutput();
    graph.addNode(GraphNodeFactory().createNode(NodeKind::WaveSource, "wave", {}));
    graph.addEdge({ "wave", "out", "output", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 0, 0.5f).succeeded());
    const auto probeId = graph.getSignalProbes().front().id;
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    REQUIRE_FALSE(commands.setSpyNoteOffTime("missing-probe", 0.3));
    REQUIRE_FALSE(commands.setSpyNoteOffTime("default-output", std::numeric_limits<double>::quiet_NaN()));
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(commands.setSpyNoteOffTime("default-output", 0.35));
    REQUIRE_FALSE(commands.setSpyNoteOffTime("default-output", 0.35));
    REQUIRE(document.isDirty());
    REQUIRE(document.revision() == revision);
    REQUIRE_FALSE(document.canUndo());
    REQUIRE(commands.setSpyNoteOffTime(probeId, 0.6));
    const auto loaded = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.presentation.spyNoteOffTimes.at("default-output") == 0.35);
    REQUIRE(loaded.presentation.spyNoteOffTimes.at(probeId) == 0.6);
    REQUIRE(commands.setSpyNoteOffTime("default-output", 0.));
    REQUIRE(document.presentation().spyNoteOffTimes.at("default-output") == 0.);
    REQUIRE(commands.setSpyNoteOffTime("default-output", 2.));
    REQUIRE(commands.setSpyNoteOffTime(probeId, 1.));
    REQUIRE(document.presentation().spyNoteOffTimes.empty());
    const auto reset = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(reset.presentation.spyNoteOffTimes.empty());
}

TEST_CASE("Waveform colours round trip as presentation metadata without audio or graph edits",
        "[cycle-v2][preset][presentation][waveform]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    REQUIRE(commands.setWaveformColourStyle("bullion"));
    REQUIRE_FALSE(commands.setWaveformColourStyle("bullion"));
    REQUIRE(document.isDirty());
    REQUIRE(document.revision() == revision);
    REQUIRE_FALSE(document.canUndo());
    const auto loaded = GraphSerializer().loadJsonString(document.toJson());
    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.presentation.waveformColourStyle == "bullion");
}

TEST_CASE("Sequence grid tempo defaults for legacy patterns and validates saved BPM",
        "[cycle-v2][preset][sequence][tempo][serialization]") {
    const auto legacy = PresetPresentationCodec::readSequenceJSON(JSON::parse(R"({"durationSeconds":4})"));
    REQUIRE(legacy.has_value());
    REQUIRE(legacy->tempoBpm == 120.0);
    PresetMidiSequence phrase = *legacy;
    phrase.tempoBpm = 137.5;
    const auto encoded = PresetPresentationCodec::writeSequenceJSON(phrase);
    const auto restored = PresetPresentationCodec::readSequenceJSON(encoded);
    REQUIRE(restored.has_value());
    REQUIRE(restored->tempoBpm == 137.5);
    for (const var& invalid : {var(0), var(301), var("120"), var(true),
            var(std::numeric_limits<double>::infinity())}) {
        auto malformed = encoded.clone();
        malformed.getDynamicObject()->setProperty("tempoBpm", invalid);
        REQUIRE_FALSE(PresetPresentationCodec::readSequenceJSON(malformed).has_value());
    }
}

TEST_CASE("Saved pack changes preserve unrelated unsaved work and graph history",
        "[cycle-v2][preset][packs]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    const auto revision = document.revision();
    commands.syncSavedPresetPack("User/Live");
    REQUIRE(document.presentation().pack == "User/Live");
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(commands.setTimeSurfaceStyle("bullion"));
    commands.syncSavedPresetPack("User/Studio");
    REQUIRE(document.isDirty());
    REQUIRE(document.presentation().timeSurfaceStyle == "bullion");
    REQUIRE(document.presentation().pack == "User/Studio");
    REQUIRE(document.revision() == revision);
    REQUIRE_FALSE(document.canUndo());
}

TEST_CASE("Preview save publishes only synchronized metadata after a successful write",
        "[cycle-v2][document-history][preset]") {
    GraphDocument document(graphWithOutput());
    GraphCommandDispatcher commands(document);
    REQUIRE(commands.setPresetTitle("Before preview"));
    const auto& history = document.history();
    const auto point = history.head();
    const auto json = document.toJson();
    TemporaryFile target(".cyclegraph");
    REQUIRE(target.getFile().replaceWithText("blocked"));
    REQUIRE_FALSE(document.save(target.getFile().getChildFile("preset.cyclegraph"), jpegPreview()));
    REQUIRE(history.sequence() == 1);
    REQUIRE(history.head() == point);
    REQUIRE(document.isDirty());
    REQUIRE(document.toJson() == json);
    REQUIRE(document.save(target.getFile(), jpegPreview()));
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(history.sequence() == 1);
    REQUIRE(history.head() != point);
    REQUIRE(history.describe(point)->toJson() == json);
    REQUIRE(history.describe(history.head())->toJson() == target.getFile().loadFileAsString());
}
