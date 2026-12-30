#include <algorithm>
#include <array>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/VertCube.h>
#include <Curve/Mesh/Vertex.h>

#include "Graph/GraphEdgeIndex.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/InteractionComplexityDiagnostics.h"
#include "Graph/NodeParameterMap.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.h"
#include "TrimeshAuthoringTestSupport.h"
#include "UI/ModulationCableBundle.h"
#include "UI/NodeCanvasAuthoring.h"
#include "UI/NodeInputQuickCreate.h"
#include "UI/NodePortLayout.h"

using namespace CycleV2;

namespace {

class NullEditorCommands final : public NodeEditorCommands {
public:
    bool publishCurveState(
            const String&,
            NodeModelStatePtr,
            const std::vector<NodeParameter>&) override {
        return true;
    }

    void beginCurveTransaction() override {}
    void commitCurveTransaction() override {}
    bool setTrimeshPrimaryAxisValue(const String&, const String&) override { return true; }
    bool toggleTrimeshLinkAxisValue(const String&, const String&) override { return true; }
    bool beginTrimeshMorphEdit(const String&, const String&, float) override { return true; }
    bool updateTrimeshMorphEditValue(float) override { return true; }
    void endTrimeshMorphEdit() override {}
    bool beginTrimeshVertexParameterEdit(const String&, const String&, float) override { return true; }
    bool updateTrimeshVertexParameterEditValue(float) override { return true; }
    void endTrimeshVertexParameterEdit() override {}
    bool showTrimeshGuideAttachmentMenu(
            const String&,
            const String&,
            Rectangle<int>) override {
        return true;
    }
    bool selectTrimeshVertexIndex(const String&, int) override { return true; }
    void persistTrimeshMeshEdits(const String&, bool) override {}
};

NodeCanvasAuthoring makeAuthoring(
        GraphDocument& document,
        GraphCommandDispatcher& commands,
        GraphPresentationModel& presentation,
        NodeEditorCommands& editorCommands) {
    presentation.refresh(document.graph(), document.revision());
    return { document, commands, presentation, editorCommands };
}

int edgeIndexFor(
        const NodeGraph& graph,
        const String& sourceNodeId,
        const String& sourcePortId,
        const String& destNodeId = {},
        const String& destPortId = {}) {
    const auto found = std::find_if(
            graph.getEdges().begin(), graph.getEdges().end(), [&](const Edge& edge) {
                return edge.sourceNodeId == sourceNodeId
                        && edge.sourcePortId == sourcePortId
                        && (destNodeId.isEmpty() || edge.destNodeId == destNodeId)
                        && (destPortId.isEmpty() || edge.destPortId == destPortId);
            });
    return found == graph.getEdges().end()
            ? -1
            : (int) std::distance(graph.getEdges().begin(), found);
}

}

TEST_CASE("Node canvas authoring preserves graph and layout semantics",
        "[cycle-v2][canvas][authoring]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 20.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", { 260.f, 80.f }));
    graph.addEdge({ "wave", "out", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });

    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto added = authoring.addNode(NodeKind::Delay, { 90.f, 80.f });
    REQUIRE(added.succeeded);
    REQUIRE(added.graphChanged);
    REQUIRE(authoring.session().selectedNodeId == added.nodeId);

    const auto inserted = authoring.spliceSelectedNodeIntoEdge(0);
    REQUIRE(inserted.succeeded);
    REQUIRE(document.graph().getEdges().size() == 2);

    const Node* wave = document.graph().findNode("wave");
    const Node* delay = document.graph().findNode(added.nodeId);
    const Node* output = document.graph().findNode("out");
    REQUIRE(wave != nullptr);
    REQUIRE(delay != nullptr);
    REQUIRE(output != nullptr);
    REQUIRE(delay->bounds.getX() >= wave->bounds.getRight() + 56.f);
    REQUIRE(output->bounds.getX() >= delay->bounds.getRight() + 56.f);

    const uint64_t revisionAfterInsert = document.revision();
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.revision() > revisionAfterInsert);
    REQUIRE(document.graph().getEdges().size() == 2);

    REQUIRE(authoring.deleteNode(added.nodeId).succeeded);
    REQUIRE(document.graph().findNode(added.nodeId) == nullptr);
}

TEST_CASE("Empty Voice Context inputs create and connect their source in one undo",
        "[cycle-v2][canvas][voice-context][authoring]") {
    struct Case {
        const char* portId;
        NodeKind sourceKind;
        const char* purpose;
    };
    const std::array<Case, 4> cases {{
            { "modulation", NodeKind::ModulationTriple, "" },
            { "unison", NodeKind::Unison, "" },
            { "pitch", NodeKind::Envelope, "pitch" },
            { "scratch", NodeKind::Envelope, "scratch" }
    }};

    for (const Case& testCase : cases) {
        GraphNodeFactory factory;
        NodeGraph graph;
        graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", { 600.f, 300.f }));
        graph.addNode(factory.createNode(NodeKind::Unison, "blocker", { 200.f, 300.f }));
        GraphDocument document(std::move(graph));
        GraphCommandDispatcher commands(document);
        GraphPresentationModel presentation;
        NullEditorCommands editorCommands;
        auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
        const PortAddress destination { "voice", testCase.portId, true };

        const auto created = authoring.createInputSource(destination);
        REQUIRE(created.succeeded);
        REQUIRE(document.graph().getNodes().size() == 3);
        REQUIRE(document.graph().getEdges().size() == 1);
        const Node* source = document.graph().findNode(created.nodeId);
        REQUIRE(source != nullptr);
        REQUIRE(source->kind == testCase.sourceKind);
        REQUIRE_FALSE(source->bounds.intersects(document.graph().findNode("blocker")->bounds));
        REQUIRE_FALSE(source->bounds.intersects(document.graph().findNode("voice")->bounds));
        if (source->kind == NodeKind::Envelope) {
            REQUIRE(envelopePurposeToString(envelopePurposeFor(*source)) == testCase.purpose);
            const auto model = std::dynamic_pointer_cast<const CurveNodeModelState>(source->model);
            REQUIRE(model != nullptr);
            REQUIRE(model->envelope() != nullptr);
            const auto& cubes = model->envelope()->getMesh().getCubes();
            REQUIRE(cubes.size() == 2);
            const float start = cubes.front()->getVertex(0)->values[Vertex::Amp];
            const float end = cubes.back()->getVertex(0)->values[Vertex::Amp];
            const bool pitch = String(testCase.purpose) == "pitch";
            REQUIRE(start == (pitch ? 0.5f : 0.f));
            REQUIRE(end == (pitch ? 0.5f : 1.f));
        }
        REQUIRE(document.graph().getEdges().front().destPortId == testCase.portId);

        REQUIRE_FALSE(authoring.createInputSource(destination).succeeded);
        REQUIRE(document.graph().getNodes().size() == 3);
        REQUIRE(authoring.undo().succeeded);
        REQUIRE(document.graph().getNodes().size() == 2);
        REQUIRE(document.graph().getEdges().empty());
        REQUIRE_FALSE(document.canUndo());
    }
}

TEST_CASE("Voice Context quick creation opens a gap in its connected source stack",
        "[cycle-v2][canvas][voice-context][authoring]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", { 600.f, 300.f }));
    graph.addNode(factory.createNode(NodeKind::ModulationTriple, "mod", { 250.f, 100.f }));
    graph.addNode(factory.createNode(NodeKind::Envelope, "pitch", { 250.f, 310.f }));
    graph.addNode(factory.createNode(NodeKind::Envelope, "scratch", { 250.f, 700.f }));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "pitch", "purpose", "Purpose", "pitch").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "scratch", "purpose", "Purpose", "scratch").succeeded());
    graph.addEdge({ "mod", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal,
            ConnectionKind::ConfigurationAttachment, AttachmentType::ModulationTriple });
    graph.addEdge({ "pitch", "env", "voice", "pitch",
            PortDomain::PitchSignal, ConnectionKind::Signal });
    graph.addEdge({ "scratch", "env", "voice", "scratch",
            PortDomain::EnvelopeSignal,
            ConnectionKind::ProcessingAttachment, AttachmentType::ScratchEnvelope });
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const float originalUpperY = document.graph().findNode("mod")->bounds.getY();
    const float originalLowerY = document.graph().findNode("pitch")->bounds.getY();

    const auto created = authoring.createInputSource({ "voice", "unison", true });
    REQUIRE(created.succeeded);
    const Node* inserted = document.graph().findNode(created.nodeId);
    REQUIRE(inserted != nullptr);
    const Node* upper = document.graph().findNode("mod");
    const Node* lower = document.graph().findNode("pitch");
    REQUIRE(upper->bounds.getY() < originalUpperY);
    REQUIRE(lower->bounds.getY() > originalLowerY);
    REQUIRE(upper->bounds.getBottom() < inserted->bounds.getY());
    REQUIRE(inserted->bounds.getBottom() < lower->bounds.getY());
    REQUIRE(document.graph().findNode("scratch")->bounds.getY() > 700.f);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode(created.nodeId) == nullptr);
    REQUIRE(document.graph().findNode("mod")->bounds.getY() == originalUpperY);
    REQUIRE(document.graph().findNode("pitch")->bounds.getY() == originalLowerY);
}

TEST_CASE("Trimesh quick creation connects Scratch and Mod Triple in one undo",
        "[cycle-v2][canvas][trimesh][quick-create]") {
    for (const bool modulation : { false, true }) {
        NodeGraph graph;
        auto target = TestSupport::populatedTrimesh("mesh");
        target.bounds.setPosition(600.f, 300.f);
        graph.addNode(std::move(target));
        graph.addNode(GraphNodeFactory().createNode(
                NodeKind::Unison, "blocker", { 200.f, 300.f }));
        GraphDocument document(std::move(graph));
        GraphCommandDispatcher commands(document);
        GraphPresentationModel presentation;
        NullEditorCommands editorCommands;
        auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
        const PortAddress destination {
                "mesh", modulation ? ModulationCableBundle::portId() : String("scratch"), true };

        const auto created = authoring.createInputSource(destination);
        REQUIRE(created.succeeded);
        const Node* source = document.graph().findNode(created.nodeId);
        const Node* mesh = document.graph().findNode("mesh");
        REQUIRE(source != nullptr);
        REQUIRE(mesh != nullptr);
        REQUIRE(source->kind == (modulation ? NodeKind::ModulationTriple : NodeKind::Envelope));
        REQUIRE(source->bounds.getRight() < mesh->bounds.getX());
        REQUIRE_FALSE(source->bounds.intersects(document.graph().findNode("blocker")->bounds));
        if (modulation) {
            REQUIRE(document.graph().getEdges().size() == 3);
            for (const String& axis : { "yellow", "red", "blue" }) {
                REQUIRE(edgeIndexFor(document.graph(), created.nodeId, axis, "mesh", axis) >= 0);
            }
        } else {
            REQUIRE(document.graph().getEdges().size() == 1);
            REQUIRE(document.graph().getEdges().front().destPortId == "scratch");
            REQUIRE(envelopePurposeFor(*source) == EnvelopePurpose::Scratch);
            const auto model = std::dynamic_pointer_cast<const CurveNodeModelState>(source->model);
            REQUIRE(model != nullptr);
            REQUIRE(model->envelope() != nullptr);
            const auto& cubes = model->envelope()->getMesh().getCubes();
            REQUIRE(cubes.size() == 2);
            REQUIRE(cubes.front()->getVertex(0)->values[Vertex::Amp] == 0.f);
            REQUIRE(cubes.back()->getVertex(0)->values[Vertex::Amp] == 1.f);
        }
        REQUIRE_FALSE(authoring.createInputSource(destination).succeeded);
        REQUIRE(authoring.undo().succeeded);
        REQUIRE(document.graph().findNode(created.nodeId) == nullptr);
        REQUIRE(document.graph().getEdges().empty());
        REQUIRE_FALSE(document.canUndo());
    }
}

TEST_CASE("Trimesh Mod Triple quick creation preserves occupied morph inputs",
        "[cycle-v2][canvas][trimesh][quick-create]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh, "mesh", { 600.f, 300.f }));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::ModulationSource, "control", { 200.f, 300.f }));
    graph.addEdge({ "control", "value", "mesh", "yellow",
            PortDomain::ControlSignal, ConnectionKind::Signal });
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const PortAddress bundle { "mesh", ModulationCableBundle::portId(), true };

    REQUIRE_FALSE(NodeInputQuickCreate::canCreate(
            document.graph().findNode("mesh"), bundle,
            GraphEdgeIndex(document.graph().getEdges())));
    REQUIRE_FALSE(authoring.createInputSource(bundle).succeeded);
    REQUIRE(document.graph().getNodes().size() == 2);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getEdges().front().sourceNodeId == "control");
    REQUIRE_FALSE(document.canUndo());
}

TEST_CASE("Guide deletion refreshes authoring state and is undoable",
        "[cycle-v2][canvas][authoring][guide][undo]") {
    NodeGraph graph;
    REQUIRE(graph.addGuideCurve({ "guide1", "G1", "Guide 1" }));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto removed = authoring.removeGuideCurve("guide1");
    REQUIRE(removed.succeeded);
    REQUIRE(removed.graphChanged);
    REQUIRE(document.graph().findGuideCurve("guide1") == nullptr);
    REQUIRE(document.canUndo());

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findGuideCurve("guide1") != nullptr);
}

TEST_CASE("Node canvas authoring keeps a toggled selection and bulk move in one undo",
        "[cycle-v2][canvas][authoring][selection]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 20.f, 30.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", { 260.f, 90.f }));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    authoring.selectNode("wave");
    REQUIRE(authoring.session().selectedNodeIds == std::vector<String> { "wave" });
    REQUIRE(authoring.toggleNodeSelection("out"));
    REQUIRE(authoring.session().selectedNodeIds
            == std::vector<String> { "wave", "out" });
    authoring.makeNodePrimary("wave");
    REQUIRE(authoring.session().selectedNodeId == "wave");
    REQUIRE_FALSE(authoring.toggleNodeSelection("wave"));
    REQUIRE(authoring.session().selectedNodeId == "out");
    REQUIRE(authoring.toggleNodeSelection("wave"));

    REQUIRE_FALSE(authoring.addNodesToSelection({ "out", "wave", "missing" }));
    REQUIRE(authoring.session().selectedNodeIds
            == std::vector<String> { "out", "wave" });
    REQUIRE(authoring.session().selectedNodeId == "wave");

    const Rectangle<float> waveStart = document.graph().findNode("wave")->bounds;
    const Rectangle<float> outStart = document.graph().findNode("out")->bounds;
    authoring.beginNodeMoveGesture();
    REQUIRE(authoring.moveSelectedNodesDuringGesture(
            authoring.session().selectedNodeIds,
            "wave",
            waveStart.translated(10.f, 5.f)));
    REQUIRE(authoring.moveSelectedNodesDuringGesture(
            authoring.session().selectedNodeIds,
            "wave",
            waveStart.translated(25.f, 12.f)));
    const auto moveResult = authoring.commitNodeMoveGesture();

    REQUIRE(moveResult.graphChanged);
    REQUIRE(document.isDirty());
    REQUIRE(document.graph().findNode("wave")->bounds
            == waveStart.translated(25.f, 12.f));
    REQUIRE(document.graph().findNode("out")->bounds
            == outStart.translated(25.f, 12.f));
    REQUIRE(document.undo());
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(document.graph().findNode("wave")->bounds == waveStart);
    REQUIRE(document.graph().findNode("out")->bounds == outStart);
}

TEST_CASE("Node canvas authors a first spectral Trimesh Spy with a live preview",
        "[cycle-v2][canvas][authoring][probe][spectral][trimesh]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const int edgeIndex = edgeIndexFor(document.graph(), "magMesh", "out");
    REQUIRE(edgeIndex >= 0);

    const auto added = authoring.toggleSignalProbe(edgeIndex, 0.5f);

    REQUIRE(added.succeeded);
    REQUIRE(added.graphChanged);
    REQUIRE(presentation.previewResult().probes.size() == 1);
    REQUIRE(presentation.previewResult().probes.front().connected);
    REQUIRE_FALSE(presentation.previewResult().probes.front().values.empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getSignalProbes().empty());
}

TEST_CASE("Deleting a scratch cable refreshes an observed spectral Trimesh",
        "[cycle-v2][canvas][authoring][probe][spectral][trimesh][scratch]") {
    auto graph = NodeGraph::createDemoGraph();
    TestSupport::populateDemoTrimesh(graph, "magMesh");
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const int meshOutputIndex = edgeIndexFor(document.graph(), "magMesh", "out");
    REQUIRE(meshOutputIndex >= 0);
    REQUIRE(authoring.toggleSignalProbe(meshOutputIndex, 0.5f).succeeded);
    REQUIRE(presentation.previewResult().probes.size() == 1);
    const auto attachedValues = presentation.previewResult().probes.front().values;

    const int scratchEdgeIndex = edgeIndexFor(
            document.graph(), "scratchEnv", "env", "magMesh", "scratch");
    REQUIRE(scratchEdgeIndex >= 0);
    REQUIRE(authoring.deleteEdge(scratchEdgeIndex).succeeded);

    REQUIRE(presentation.previewResult().probes.size() == 1);
    REQUIRE(presentation.previewResult().probes.front().connected);
    REQUIRE(presentation.previewResult().probes.front().values != attachedValues);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(presentation.previewResult().probes.front().values == attachedValues);
}

TEST_CASE("A newly authored Scratch envelope connects to Voice Context after publication",
        "[cycle-v2][canvas][authoring][envelope][scratch]") {
    NodeGraph graph;
    GraphNodeFactory factory;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto added = authoring.addNode(NodeKind::Envelope, { 20.f, 20.f });
    REQUIRE(added.succeeded);
    commands.beginTransientEdit();
    REQUIRE(commands.setNodeParameter(added.nodeId, "purpose", "Purpose", "pitch").succeeded());
    REQUIRE(commands.setNodeParameter(added.nodeId, "purpose", "Purpose", "scratch").succeeded());
    commands.commitTransientEdit();
    const Node* envelope = document.graph().findNode(added.nodeId);
    REQUIRE(envelope != nullptr);
    REQUIRE(envelope->outputs.front().connectionKind == ConnectionKind::ProcessingAttachment);
    REQUIRE(authoring.connectPorts(
            { added.nodeId, "env", false },
            { "voice", "scratch", true }).succeeded);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getEdges().front().isProcessingAttachment());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode(added.nodeId)->outputs.front().connectionKind
            == ConnectionKind::Signal);
}

TEST_CASE("Deleting a cable removes its Spy and restores both with undo",
        "[cycle-v2][document-history][canvas][authoring][probe][cable]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", {}));
    graph.addEdge({
            "wave", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.toggleSignalProbe(0, 0.5f).succeeded);
    REQUIRE(document.graph().getSignalProbes().size() == 1);
    REQUIRE(authoring.deleteEdge(0).succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(document.graph().getSignalProbes().empty());
    const auto& history = document.history();
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(history.changes(history.sequence()).size() > 0);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(history.describe(history.head())->toJson() == document.toJson());
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getSignalProbes().size() == 1);
}

TEST_CASE("Deleting another branch leaves a Spy anchored to its surviving cable",
        "[cycle-v2][canvas][authoring][probe][cable]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "first", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceOutput, "second", {}));
    graph.addEdge({
            "wave", "out", "first", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({
            "wave", "out", "second", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.toggleSignalProbe(0, 0.5f).succeeded);
    REQUIRE(authoring.deleteEdge(1).succeeded);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getSignalProbes().size() == 1);
    REQUIRE(document.graph().getSignalProbes().front().anchorDestNodeId == "first");
}

TEST_CASE("Deleting an inline panning cable removes the pan and its Spy",
        "[cycle-v2][canvas][authoring][pan][probe][cable]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::SpectralLayer, "pan", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", {}));
    graph.addEdge({
            "wave", "out", "pan", "in",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({
            "pan", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });
    for (int index = 0; index < 64; ++index) {
        graph.addNode(factory.createNode(
                NodeKind::Delay,
                "unrelated-" + String(index),
                {}));
    }
    AudioSampleResource audio { "unrelated-audio", "Unrelated.wav", 48000.0, {} };
    audio.samples.resize(16384);
    graph.addAudioResource(std::move(audio));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.toggleSignalProbe(0, 0.5f).succeeded);
    REQUIRE(authoring.toggleSignalProbe(1, 0.5f).succeeded);
    REQUIRE(document.graph().getSignalProbes().size() == 2);
    InteractionComplexityDiagnostics::reset();
    REQUIRE(authoring.deleteEdge(0).succeeded);
    REQUIRE(InteractionComplexityDiagnostics::counts().graphCopies == 0);
    REQUIRE(InteractionComplexityDiagnostics::counts().audioSamplesCopied == 0);
    REQUIRE(document.graph().findNode("pan") == nullptr);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(document.graph().getSignalProbes().empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode("pan") != nullptr);
    REQUIRE(document.graph().getEdges().size() == 2);
    REQUIRE(document.graph().getSignalProbes().size() == 2);
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.graph().findNode("pan") == nullptr);
    REQUIRE(document.graph().getSignalProbes().empty());
}

TEST_CASE("Node port layout cycling survives document serialization",
        "[cycle-v2][canvas][authoring][layout]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Add, "add", {}));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Envelope, "envelope", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.cycleOperationPortLayout("add").succeeded);
    REQUIRE(document.graph().findNode("add")->reverseInputPortOrder);
    REQUIRE(authoring.cycleOperationPortLayout("add").succeeded);
    REQUIRE(authoring.cycleOutputSide("mesh").succeeded);
    REQUIRE(authoring.cycleOutputSide("envelope").succeeded);
    const Node* editedAdd = document.graph().findNode("add");
    const Node* editedMesh = document.graph().findNode("mesh");
    const Node* editedEnvelope = document.graph().findNode("envelope");
    REQUIRE(editedAdd->inputs[0].side == PortSide::Left);
    REQUIRE(editedAdd->inputs[1].side == PortSide::Top);
    REQUIRE_FALSE(editedAdd->reverseInputPortOrder);
    REQUIRE(editedMesh->outputs[0].side == PortSide::Bottom);
    REQUIRE(editedEnvelope->outputs[0].side == PortSide::Bottom);
    REQUIRE(authoring.cycleOutputSide("envelope").succeeded);
    REQUIRE(document.graph().findNode("envelope")->outputs[0].side == PortSide::Top);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode("envelope")->outputs[0].side == PortSide::Bottom);

    GraphDocument restored;
    REQUIRE(restored.loadJson(document.toJson(), false));
    const Node* restoredAdd = restored.graph().findNode("add");
    const Node* restoredMesh = restored.graph().findNode("mesh");
    const Node* restoredEnvelope = restored.graph().findNode("envelope");
    REQUIRE(restoredAdd->inputs[0].side == PortSide::Left);
    REQUIRE(restoredAdd->inputs[1].side == PortSide::Top);
    REQUIRE(restoredMesh->outputs[0].side == PortSide::Bottom);
    REQUIRE(restoredEnvelope->outputs[0].side == PortSide::Bottom);
}

TEST_CASE("Two-input port order is undoable and survives serialization",
        "[cycle-v2][canvas][authoring][layout]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::StereoJoin, "join", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const Node* initial = document.graph().findNode("join");
    REQUIRE(initial != nullptr);
    const String firstId = initial->inputs[0].id;
    const String secondId = initial->inputs[1].id;
    REQUIRE(authoring.cycleOperationPortLayout("join").succeeded);
    const Node* reversed = document.graph().findNode("join");
    REQUIRE(operationPortLayout(*reversed) == OperationPortLayout::SideReversed);
    REQUIRE(reversed->inputs[0].id == firstId);
    REQUIRE(reversed->inputs[1].id == secondId);

    GraphDocument restored;
    REQUIRE(restored.loadJson(document.toJson(), false));
    const Node* loaded = restored.graph().findNode("join");
    REQUIRE(loaded != nullptr);
    REQUIRE(operationPortLayout(*loaded) == OperationPortLayout::SideReversed);
    REQUIRE(loaded->inputs[0].id == firstId);
    REQUIRE(loaded->inputs[1].id == secondId);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(operationPortLayout(*document.graph().findNode("join"))
            == OperationPortLayout::Side);
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(operationPortLayout(*document.graph().findNode("join"))
            == OperationPortLayout::SideReversed);
}

TEST_CASE("Single input and output port layouts cycle forward and undo",
        "[cycle-v2][canvas][authoring][layout]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Delay, "delay", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.cycleSinglePortLayout("delay").succeeded);
    const Node* delay = document.graph().findNode("delay");
    REQUIRE(delay->inputs.front().side == PortSide::Left);
    REQUIRE(delay->outputs.front().side == PortSide::Bottom);

    REQUIRE(authoring.cycleSinglePortLayout("delay").succeeded);
    delay = document.graph().findNode("delay");
    REQUIRE(delay->inputs.front().side == PortSide::Top);
    REQUIRE(delay->outputs.front().side == PortSide::Bottom);

    REQUIRE(authoring.cycleSinglePortLayout("delay").succeeded);
    delay = document.graph().findNode("delay");
    REQUIRE(delay->inputs.front().side == PortSide::Left);
    REQUIRE(delay->outputs.front().side == PortSide::Right);

    REQUIRE(authoring.undo().succeeded);
    delay = document.graph().findNode("delay");
    REQUIRE(delay->inputs.front().side == PortSide::Top);
    REQUIRE(delay->outputs.front().side == PortSide::Bottom);
}

TEST_CASE("Hosted effect editors open without requiring a compact preview",
        "[cycle-v2][canvas][authoring][effects]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Reverb, "reverb", {}));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Delay, "delay", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.openEditor("reverb").succeeded);
    REQUIRE(authoring.session().expandedNodeId == "reverb");
    REQUIRE(authoring.openEditor("delay").succeeded);
    REQUIRE(authoring.session().expandedNodeId == "delay");
}

TEST_CASE("Undo and redo retain an editor for a surviving Trimesh node",
        "[cycle-v2][canvas][authoring][trimesh][undo]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.openEditor("mesh").succeeded);
    REQUIRE(authoring.setNodeParameter("mesh", "range", "Range", "0.7").succeeded);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(authoring.session().expandedNodeId == "mesh");
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(authoring.session().expandedNodeId == "mesh");
}

TEST_CASE("Bundled modulation connection and deletion are single undoable gestures",
        "[cycle-v2][canvas][authoring][modulation]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::ModulationTriple,
            "triple",
            {}));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto connected = authoring.connectPorts(
            { "triple", ModulationCableBundle::portId(), false },
            { "mesh", ModulationCableBundle::portId(), true });
    REQUIRE(connected.succeeded);
    REQUIRE(document.graph().getEdges().size() == 3);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 3);

    const auto removed = authoring.deleteEdge(0);
    REQUIRE(removed.succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 3);
}

TEST_CASE("Bundled modulation connection captures only affected edge state",
        "[cycle-v2][canvas][authoring][modulation][complexity]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::ModulationTriple,
            "triple",
            {}));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            {}));
    for (int index = 0; index < 64; ++index) {
        graph.addNode(GraphNodeFactory().createNode(
                NodeKind::Delay,
                "unrelated-" + String(index),
                {}));
    }
    AudioSampleResource audio { "unrelated-audio", "Unrelated.wav", 48000.0, {} };
    audio.samples.resize(16384);
    graph.addAudioResource(std::move(audio));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    REQUIRE(commands.setMeshDimensions("mesh", 3).succeeded());
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    InteractionComplexityDiagnostics::reset();

    REQUIRE(authoring.connectPorts(
            { "triple", ModulationCableBundle::portId(), false },
            { "mesh", ModulationCableBundle::portId(), true }).succeeded);
    REQUIRE(InteractionComplexityDiagnostics::counts().graphCopies == 0);
    REQUIRE(InteractionComplexityDiagnostics::counts().audioSamplesCopied == 0);
    REQUIRE(document.graph().getEdges().size() == 3);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 3);
    InteractionComplexityDiagnostics::reset();
    REQUIRE(authoring.deleteEdge(0).succeeded);
    REQUIRE(InteractionComplexityDiagnostics::counts().graphCopies == 0);
    REQUIRE(InteractionComplexityDiagnostics::counts().audioSamplesCopied == 0);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 3);
}

TEST_CASE("Modulation triple default attachment is one undoable side-socket gesture",
        "[cycle-v2][canvas][authoring][modulation][voice-context]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::ModulationTriple,
            "triple",
            {}));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::VoiceContext,
            "voice",
            {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto connected = authoring.connectPorts(
            { "triple", ModulationCableBundle::portId(), false },
            { "voice", "modulation", true });

    REQUIRE(connected.succeeded);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getEdges().front().attachmentType
            == AttachmentType::ModulationTriple);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 1);
}

TEST_CASE("Envelope modulation bundle authors red and blue as one gesture",
        "[cycle-v2][canvas][authoring][modulation][envelope]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::ModulationTriple,
            "triple",
            {}));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::Envelope,
            "envelope",
            {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto connected = authoring.connectPorts(
            { "triple", ModulationCableBundle::portId(), false },
            { "envelope", ModulationCableBundle::portId(), true });
    REQUIRE(connected.succeeded);
    REQUIRE(document.graph().getEdges().size() == 2);
    REQUIRE(document.graph().getEdges()[0].sourcePortId == "red");
    REQUIRE(document.graph().getEdges()[0].destPortId == "red");
    REQUIRE(document.graph().getEdges()[1].sourcePortId == "blue");
    REQUIRE(document.graph().getEdges()[1].destPortId == "blue");

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 2);

    REQUIRE(authoring.deleteEdge(0).succeeded);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().getEdges().size() == 2);
}

TEST_CASE("Rejected modulation bundle rolls back earlier routes",
        "[cycle-v2][canvas][authoring][modulation]") {
    NodeGraph graph;
    Node source = GraphNodeFactory().createNode(NodeKind::ModulationTriple, "triple", {});
    source.outputs.erase(std::remove_if(
            source.outputs.begin(),
            source.outputs.end(),
            [](const Port& port) { return port.id == "blue"; }),
            source.outputs.end());
    graph.addNode(std::move(source));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Envelope, "envelope", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const uint64_t revision = document.revision();

    const auto result = authoring.connectPorts(
            { "triple", ModulationCableBundle::portId(), false },
            { "envelope", ModulationCableBundle::portId(), true });

    REQUIRE(result.handled);
    REQUIRE_FALSE(result.succeeded);
    REQUIRE(result.graphEditCode == GraphEditCode::MissingPort);
    REQUIRE(document.graph().getEdges().empty());
    REQUIRE(document.revision() == revision);
    REQUIRE_FALSE(document.canUndo());
}

TEST_CASE("Effect parameter edits request an open-editor rebind",
        "[cycle-v2][canvas][authoring][effects]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Reverb, "reverb", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.openEditor("reverb").succeeded);
    const auto edited = authoring.setNodeParameter(
            "reverb", "highPass", "High Pass", "1");
    REQUIRE(edited.succeeded);
    REQUIRE(edited.graphChanged);
    REQUIRE(edited.effects.editorBindingChanged);
    REQUIRE(edited.effects.repaintRequested);
}

TEST_CASE("Inline Pan drag publishes one undoable parameter gesture",
        "[cycle-v2][canvas][authoring][pan]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::SpectralLayer, "pan", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.beginSpectralPanGesture("pan"));
    REQUIRE(authoring.updateSpectralPanGesture(0.47f));
    REQUIRE(NodeParameterMap(*document.graph().findNode("pan"))
            .floatValue("pan", 0.f) == 0.5f);
    REQUIRE(authoring.updateSpectralPanGesture(0.03f));
    REQUIRE(NodeParameterMap(*document.graph().findNode("pan"))
            .floatValue("pan", 1.f) == 0.f);
    REQUIRE(authoring.updateSpectralPanGesture(0.75f));
    REQUIRE(authoring.updateSpectralPanGesture(0.97f));
    REQUIRE(NodeParameterMap(*document.graph().findNode("pan"))
            .floatValue("pan", 0.f) == 1.f);
    REQUIRE_FALSE(document.canUndo());

    const auto committed = authoring.endSpectralPanGesture();
    REQUIRE(committed.succeeded);
    REQUIRE(committed.graphChanged);
    REQUIRE(document.canUndo());
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(NodeParameterMap(*document.graph().findNode("pan"))
            .floatValue("pan", 0.f) == 0.5f);
}

TEST_CASE("Output gain drag publishes one transient undoable DSP gesture",
        "[cycle-v2][canvas][authoring][output][gain]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Gain, "output", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    REQUIRE(authoring.beginOutputGainGesture("output"));
    REQUIRE(authoring.updateOutputGainGesture(0.62f));
    REQUIRE(authoring.updateOutputGainGesture(0.78f));
    REQUIRE(NodeParameterMap(*document.graph().findNode("output"))
            .floatValue("gain", 0.f) == 0.5f);
    REQUIRE(NodeParameterMap(*commands.editingGraph().findNode("output"))
            .floatValue("gain", 0.f) == 0.78f);
    REQUIRE_FALSE(document.canUndo());

    const auto committed = authoring.endOutputGainGesture();
    REQUIRE(committed.succeeded);
    REQUIRE(committed.graphChanged);
    REQUIRE(document.canUndo());
    REQUIRE(hasImpact(
            document.lastChange().parameterImpacts,
            ParameterImpact::DspConfiguration));
    REQUIRE(NodeParameterMap(*document.graph().findNode("output"))
            .floatValue("gain", 0.f) == 0.78f);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(NodeParameterMap(*document.graph().findNode("output"))
            .floatValue("gain", 0.f) == 0.5f);
}

TEST_CASE("Pan can be added to a cable as one undoable authoring command",
        "[cycle-v2][canvas][authoring][pan][cable]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", { 0.f, 0.f }));
    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", { 20.f, 80.f });
    for (NodeParameter& parameter : mesh.parameters) {
        if (parameter.id == "signalType") {
            parameter.value = "spectralMagnitude";
        }
    }
    graph.addNode(std::move(mesh));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", { 520.f, 80.f }));
    graph.addEdge({
            "voice", "context", "mesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal });
    graph.addEdge({
            "mesh", "out", "ifft", "mag",
            PortDomain::ControlSignal, ConnectionKind::Signal });

    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto inserted = authoring.insertPanIntoEdge(1, { 220.f, 80.f });
    REQUIRE(inserted.succeeded);
    REQUIRE(inserted.graphChanged);
    REQUIRE(document.graph().getEdges().size() == 3);
    const Node* pan = document.graph().findNode(inserted.nodeId);
    REQUIRE(pan != nullptr);
    REQUIRE(pan->kind == NodeKind::SpectralLayer);
    REQUIRE(authoring.session().selectedNodeId == pan->id);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode(inserted.nodeId) == nullptr);
    REQUIRE(document.graph().getEdges().size() == 2);
}

TEST_CASE("Pan can be removed from a cable as one undoable authoring command",
        "[cycle-v2][canvas][authoring][pan][cable]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 0.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::SpectralLayer, "pan", { 220.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", { 440.f, 0.f }));
    graph.addEdge({
            "wave", "out", "pan", "in",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "pan", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });

    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto removed = authoring.removePanFromCable("pan");
    REQUIRE(removed.succeeded);
    REQUIRE(removed.graphChanged);
    REQUIRE(document.graph().findNode("pan") == nullptr);
    REQUIRE(document.graph().getEdges().size() == 1);
    REQUIRE(document.graph().getEdges().front().sourceNodeId == "wave");
    REQUIRE(document.graph().getEdges().front().destNodeId == "output");

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode("pan") != nullptr);
    REQUIRE(document.graph().getEdges().size() == 2);
}

TEST_CASE("Time cable Pan supports a complete edit and undo sequence",
        "[cycle-v2][canvas][authoring][pan][time]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", { 0.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 300.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", { 600.f, 0.f }));
    graph.addEdge({
            "voice", "context", "wave", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "wave", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });

    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);

    const auto inserted = authoring.insertPanIntoEdge(1, { 450.f, 0.f });
    REQUIRE(inserted.succeeded);
    REQUIRE(inserted.effects.repaintRequested);
    REQUIRE(authoring.beginSpectralPanGesture(inserted.nodeId));
    REQUIRE(authoring.updateSpectralPanGesture(0.2f));
    REQUIRE(authoring.updateSpectralPanGesture(0.8f));
    const auto committed = authoring.endSpectralPanGesture();
    REQUIRE(committed.succeeded);
    REQUIRE(committed.effects.repaintRequested);
    REQUIRE(NodeParameterMap(*document.graph().findNode(inserted.nodeId))
            .floatValue("pan", 0.f) == 0.8f);

    REQUIRE(authoring.undo().succeeded);
    REQUIRE(NodeParameterMap(*document.graph().findNode(inserted.nodeId))
            .floatValue("pan", 0.f) == 0.5f);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(document.graph().findNode(inserted.nodeId) == nullptr);
}

TEST_CASE("Explanation undo and redo preserve the prepared canvas audio plan",
        "[cycle-v2][explanations][authoring]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    NullEditorCommands editorCommands;
    auto authoring = makeAuthoring(document, commands, presentation, editorCommands);
    const auto audioRevision = presentation.audioPlanRevision();
    const auto presentationRevision = presentation.revision();
    const auto compilations = presentation.compilationCount();
    const auto previewRenders = presentation.previewRenderCount();
    presentation.resetPerformanceMetrics();
    REQUIRE(commands.setPresetDescription("Play gently for a soft attack").changed);
    REQUIRE(authoring.undo().succeeded);
    REQUIRE(authoring.redo().succeeded);
    REQUIRE(presentation.audioPlanRevision() == audioRevision);
    REQUIRE(presentation.revision() == presentationRevision);
    REQUIRE(presentation.compilationCount() == compilations);
    REQUIRE(presentation.previewRenderCount() == previewRenders);
    REQUIRE(document.presentation().description == "Play gently for a soft attack");
}
