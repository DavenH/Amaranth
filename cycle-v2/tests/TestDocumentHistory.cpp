#include <catch2/catch_test_macros.hpp>

#include "Graph/DocumentReport.h"
#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphNodeFactory.h"

using namespace CycleV2;

TEST_CASE("Document journal follows committed drags across forks", "[cycle-v2][document-history]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Delay, "delay", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    const auto& history = document.history();
    const auto edit = [&](const String& value) {
        return commands.setNodeParameter("delay", "time", "Time", value);
    };
    const auto initial = document.graph().findNodeParameter("delay", "time")->value;
    const auto a = history.head();
    const auto start = document.toJson();
    commands.beginTransientEdit();
    REQUIRE(edit("0.7").changed);
    REQUIRE(edit("0.8").changed);
    REQUIRE(history.sequence() == 0);
    commands.cancelTransientEdit();
    commands.beginTransientEdit();
    REQUIRE(edit("0.8").changed);
    REQUIRE(edit(initial).changed);
    commands.commitTransientEdit();
    REQUIRE_FALSE(commands.setNodeParameter("missing", "time", "Time", "0.2").succeeded());
    REQUIRE(history.sequence() == 0);
    commands.beginTransientEdit();
    REQUIRE(edit("0.7").changed);
    REQUIRE(edit("0.8").changed);
    REQUIRE(history.sequence() == 0);
    commands.commitTransientEdit();
    auto b = history.head();
    REQUIRE(history.sequence() == 1);
    const auto changes = history.changes(1);
    REQUIRE(changes[0]["owner"] == "delay");
    REQUIRE(changes[0]["field"] == "time");
    REQUIRE(JSONUtils::deepEqual(history.compare(a, b), changes));
    REQUIRE(edit("0.6").changed);
    auto c = history.head();
    const auto abandoned = document.toJson();
    REQUIRE(document.undo());
    REQUIRE(history.head() == b);
    REQUIRE(document.redo());
    REQUIRE(history.head() == c);
    REQUIRE(document.undo());
    REQUIRE(edit("0.4").changed);
    auto d = history.head();
    REQUIRE_FALSE(document.canRedo());
    REQUIRE(history.sequence() == 6);
    REQUIRE(history.event(5).original == 2);
    REQUIRE(history.event(6).before == b);
    REQUIRE(history.describe(a)->toJson() == start);
    REQUIRE(history.describe(c)->toJson() == abandoned);
    REQUIRE(history.describe(d)->toJson() == document.toJson());
    REQUIRE(history.compare(c, d)[0]["id"].toString() == "node/delay/parameter/time");
    REQUIRE(history.compare(a, d)[0]["after"].isDouble());
    REQUIRE((double) history.compare(c, d)[0]["before"] == 0.6);
    REQUIRE((double) history.compare(d, c)[0]["before"] == 0.4);
}

TEST_CASE("Nested edits expose committed endpoints and presentation survives graph undo",
        "[cycle-v2][document-history]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    const auto& history = document.history();
    const auto original = document.toJson();
    auto baseline = history.head();
    commands.beginCompoundEdit();
    REQUIRE(commands.moveNode("waveMesh", { 55, 60 }).changed);
    commands.beginCompoundEdit();
    REQUIRE(commands.addNode(NodeKind::Delay, { 110, 80 }).succeeded());
    REQUIRE_FALSE(commands.commitCompoundEdit());
    REQUIRE(history.sequence() == 0);
    REQUIRE(history.describe(baseline)->toJson() == original);
    REQUIRE(commands.commitCompoundEdit());
    REQUIRE(history.sequence() == 1);
    auto changed = history.head();
    auto captured = document.toJson();
    REQUIRE(history.describe(changed)->toJson() == captured);
    REQUIRE(commands.setPresetTags({ "bright" }));
    REQUIRE(document.undo());
    REQUIRE(history.head() != baseline);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(history.describe(baseline)->toJson() == original);
    REQUIRE(history.describe(changed)->toJson() == captured);
    REQUIRE(document.redo());
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(commands.setPresetDescription("Original description").changed);
    REQUIRE(commands.setNodeRationale("waveMesh", "Listen").changed);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(document.undo());
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    auto epoch = history.epoch();
    REQUIRE_FALSE(document.loadJson("bad", false));
    REQUIRE(history.epoch() == epoch);
    REQUIRE(document.loadJson(original));
    REQUIRE(history.event(history.sequence()).operation == "replace");
    REQUIRE(document.undo());
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(document.loadJson(original, false));
    REQUIRE(history.epoch() != epoch);
    REQUIRE(history.sequence() == 0);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
}

TEST_CASE("Retained history outlives undo and rebases both sides of an oversized edit",
        "[cycle-v2][document-history]") {
    for (size_t budget : { 1u, 32u * 1024 * 1024 }) {
        NodeGraph graph;
        graph.addNode(GraphNodeFactory().createNode(NodeKind::Delay, "delay", {}));
        GraphDocument document(std::move(graph), budget);
        GraphCommandDispatcher commands(document);
        const auto& history = document.history();
        std::vector<String> endpoints { document.toJson() };
        for (int i = 0; i < 70; ++i) {
            REQUIRE(commands.setNodeParameter("delay", "time", "Time", i % 2 ? "0.7" : "0.8").changed);
            endpoints.push_back(document.toJson());
        }
        REQUIRE(history.sequence() == 70);
        REQUIRE(history.oversized() == (budget == 1));
        REQUIRE(history.oldestCursor() == (budget == 1 ? 69 : 0));
        for (auto seq = history.oldestCursor() + 1; seq <= 70; ++seq) {
            auto event = history.event(seq);
            REQUIRE(history.replayDistance(event.after) <= 31);
            REQUIRE(history.describe(event.before)->toJson() == endpoints[seq - 1]);
            REQUIRE(history.describe(event.after)->toJson() == endpoints[seq]);
        }
        for (int i = 0; i < 64; ++i) {
            REQUIRE(document.undo());
        }
        REQUIRE_FALSE(document.undo());
        REQUIRE(history.event(history.sequence()).original == 7);
        REQUIRE(history.describe(history.head())->toJson() == endpoints[6]);
        REQUIRE(document.redo());
        REQUIRE(history.describe(history.head())->toJson() == endpoints[7]);
    }
}

TEST_CASE("Factory document checkpoints bound replay across edits", "[cycle-v2][document-history]") {
    auto file = File(CYCLE_V2_SOURCE_DIR).getChildFile("content/presets/ooh-aah.cyclegraph");
    GraphDocument document;
    REQUIRE(document.loadJson(file.loadFileAsString(), false));
    GraphCommandDispatcher commands(document);
    auto& history = document.history();
    size_t worst {};
    double serialization {};
    double commits {};
    for (int i = 0; i < 65; ++i) {
        auto start = Time::getMillisecondCounterHiRes();
        auto result = commands.setNodeParameter("delay", "wet", "Wet", i % 2 ? "0.43" : "0.83");
        auto end = Time::getMillisecondCounterHiRes();
        REQUIRE(result.changed);
        commits += end - start;
        auto json = document.toJson();
        serialization += Time::getMillisecondCounterHiRes() - end;
        worst = std::max(worst, history.replayDistance(history.head()));
        if (i % 31 == 0 || i == 64) {
            REQUIRE(history.describe(history.head())->toJson() == json);
        }
    }
    INFO("65 factory edits, retained bytes " << history.retainedBytes() << ", max replay " << worst
            << ", commit ms " << commits << ", publication serialization ms " << serialization);
    REQUIRE(worst == 31);
    REQUIRE(history.compare(history.event(1).after, history.event(3).after).size() == 0);
}

TEST_CASE("Group replay preserves placement, order and compound metadata", "[cycle-v2][document-history]") {
    NodeGraph graph;
    for (auto id : { "a", "b", "c", "d" }) {
        graph.addNode(GraphNodeFactory().createNode(NodeKind::Gain, id, {}));
    }
    REQUIRE(graph.addNodeGroup({ "ab", "First", { "a", "b" } }));
    REQUIRE(graph.addNodeGroup({ "cd", "Last", { "c", "d" } }));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    const auto& history = document.history();
    REQUIRE(commands.setGroupInformationCard("ab", Point<float> { 2, 3 }).changed);
    auto ordered = document.toJson();
    auto before = history.head();
    REQUIRE(commands.ungroupNodes("ab").changed);
    REQUIRE(document.undo());
    REQUIRE(document.toJson() == ordered);
    REQUIRE(history.head() == before);
    REQUIRE(history.describe(before)->toJson() == ordered);

    commands.beginCompoundEdit();
    REQUIRE(commands.setPresetTitle("Discard"));
    REQUIRE(commands.moveNode("a", { 25, 70 }).changed);
    REQUIRE(history.head() == before);
    commands.cancelCompoundEdit();
    REQUIRE(document.toJson() == ordered);
    commands.beginCompoundEdit();
    REQUIRE(commands.setPresetTitle("Keep"));
    REQUIRE(commands.moveNode("a", { 25, 70 }).changed);
    REQUIRE(commands.commitCompoundEdit());
    REQUIRE(history.sequence() == 4);
    REQUIRE(history.changes(4).size() == 2);
    REQUIRE(document.undo());
    REQUIRE(document.presentation().title == "Keep");
    REQUIRE(history.head() != before);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
}

TEST_CASE("Detached editor data and failed preview saves cannot rewrite history", "[cycle-v2][document-history]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    const auto& history = document.history();
    auto editor = JSON::parse(R"({"view":{"width":5}})");
    REQUIRE(commands.setNodeEditorState("waveMesh", editor).changed);
    auto expected = document.toJson();
    auto copy = history.describe(history.head());
    copy->graph.findNode("waveMesh")->editorState["view"].getDynamicObject()->setProperty("width", 7);
    REQUIRE(history.describe(history.head())->toJson() == expected);
    REQUIRE(document.toJson() == expected);
    const auto point = history.head();
    REQUIRE_FALSE(document.save(File(), PresetPreviewImage()));
    REQUIRE(history.head() == point);
    REQUIRE(document.toJson() == expected);
    commands.syncSavedPresetPack("Example");
    REQUIRE(history.sequence() == 1);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(history.describe(point)->toJson() == expected);
}

TEST_CASE("Independent consumers can reproduce the State Provider branch fixture",
        "[cycle-v2][document-history]") {
    const File root(CYCLE_V2_SOURCE_DIR);
    GraphDocument document;
    REQUIRE(document.loadJson(root.getChildFile("content/presets/ooh-aah.cyclegraph").loadFileAsString(), false));
    GraphCommandDispatcher commands(document);
    const auto& history = document.history();
    const auto drag = [&](const String& finalValue) {
        commands.beginTransientEdit();
        REQUIRE(commands.setNodeParameter("delay", "wet", "Wet", "0.57").changed);
        REQUIRE(commands.setNodeParameter("delay", "wet", "Wet", finalValue).changed);
        commands.commitTransientEdit();
    };
    const auto poll = [&](const var& request) {
        return State::documentReport(history, "readDocumentEdits", request);
    };
    drag("0.83");
    auto request = JSON::parse(R"({"through":"1","after":"0"})");
    request.getDynamicObject()->setProperty("epoch", history.epoch());
    auto frozen = poll(request);
    REQUIRE(document.undo());
    REQUIRE(document.redo());
    REQUIRE(document.undo());
    drag("0.42");
    REQUIRE(JSONUtils::deepEqual(poll(request), frozen));
    const auto fixture = JSON::parse(root.getSiblingFile("sdk").getChildFile("state-provider/v1.1/branch.json"));
    auto page = poll({});
    REQUIRE(page["events"].size() == 5);
    page.getDynamicObject()->setProperty("epoch", fixture["epoch"]);
    for (int i = 0; i < 5; ++i) {
        page["events"][i].getDynamicObject()->setProperty("created", fixture["events"][i]["created"]);
    }
    INFO(JSON::toString(page).toStdString());
    REQUIRE(JSONUtils::deepEqual(page, fixture));
}
