#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "NodeGraphTestAccess.h"

#include "TrimeshAuthoringTestSupport.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphDocument.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Graph/NodeParameterMap.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Runtime/GraphAudioExecutor.h"
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Mesh/Vertex.h>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace CycleV2;

namespace {

GraphLoadResult loadObject(std::unique_ptr<DynamicObject> object) {
    return GraphSerializer().readJSON(var(object.release()));
}

File resource(const String& name) {
  #if defined(CYCLE_V2_SOURCE_DIR)
    return File(String(CYCLE_V2_SOURCE_DIR)).getChildFile("resources").getChildFile(name);
  #else
    return File();
  #endif
}

File contentPreset(const String& name) {
  #if defined(CYCLE_V2_SOURCE_DIR)
    return File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile(name);
  #else
    return File();
  #endif
}

File graphTestOutputFile(const String& name) {
    const File outputDirectory(String(CYCLE_V2_TEST_OUTPUT_DIR));
    ignoreUnused(outputDirectory.createDirectory());
    return outputDirectory.getNonexistentChildFile(name, ".cyclegraph");
}

bool hasGuideAssignment(
        const NodeGraph& graph,
        const String& guideId,
        const String& destination,
        const String& port) {
    const String prefix = "guide.cube.";
    if (!port.startsWith(prefix)) {
        return false;
    }
    const String suffix = port.fromFirstOccurrenceOf(prefix, false, false);
    const int cubeIndex = suffix.upToFirstOccurrenceOf(".", false, false).getIntValue();
    const String field = suffix.fromFirstOccurrenceOf(".", false, false);
    const auto expectedField = field == "time" ? GuideCurveField::Time
            : field == "red" ? GuideCurveField::Red
            : field == "blue" ? GuideCurveField::Blue
            : field == "phase" ? GuideCurveField::Phase
            : field == "amp" ? GuideCurveField::Amplitude
            : GuideCurveField::Curve;
    return std::any_of(
            graph.getGuideAssignments().begin(), graph.getGuideAssignments().end(),
            [&](const GuideCurveAssignment& assignment) {
                return assignment.guideId == guideId
                        && assignment.targets(destination, { cubeIndex, expectedField });
            });
}

size_t preparedGuideAssignmentCount(const GraphCompileResult& compiled) {
    size_t result {};
    for (const auto& step : compiled.plan.steps) {
        const auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
                step.configuration.value);
        if (configuration != nullptr) {
            result += configuration->guideAssignmentCount;
        }
    }

    return result;
}

}

TEST_CASE("Graph JSON is canonical and byte stable", "[cycle-v2][graph]") {
    const NodeGraph source = NodeGraph::createDemoGraph();
    const GraphSerializer serializer;
    const String encoded = serializer.toJsonString(source);
    const GraphLoadResult loaded = serializer.loadJsonString(encoded);

    REQUIRE(loaded.succeeded());
    REQUIRE(encoded.trimStart().startsWithChar('{'));
    REQUIRE(encoded.endsWith("\n"));
    REQUIRE(encoded.contains("\"format\": \"cycle-v2-graph\""));
    REQUIRE_FALSE(encoded.contains("<cycleV2Graph"));
    REQUIRE_FALSE(encoded.contains("&quot;"));
    REQUIRE(serializer.toJsonString(loaded.graph) == encoded);
}

TEST_CASE("Graph JSON preserves authored Guide noise seeds", "[cycle-v2][graph][guide]") {
    NodeGraph source;
    GuideCurveResource guide;
    guide.id = "guide1";
    guide.shortLabel = "G1";
    guide.noise = 0.5f;
    guide.noiseSeed = 6585;
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.5f, 1.f },
            { 2, 0.95f, 0.5f, 1.f }
    }));
    guide.model = CurveNodeModelState::copyOf(curve, 1);
    REQUIRE(source.addGuideCurve(std::move(guide)));

    const GraphSerializer serializer;
    const String encoded = serializer.toJsonString(source);
    const GraphLoadResult loaded = serializer.loadJsonString(encoded);

    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    const GuideCurveResource* restored = loaded.graph.findGuideCurve("guide1");
    REQUIRE(restored != nullptr);
    REQUIRE(restored->noiseSeed == 6585);
    REQUIRE(encoded.contains("\"noiseSeed\": 6585"));
}

TEST_CASE("Graph documents save canonical JSON with stable line endings",
        "[cycle-v2][graph]") {
    const File destination = graphTestOutputFile("cycle-v2-canonical-graph");
    GraphDocument document(NodeGraph::createDemoGraph());

    REQUIRE(document.save(destination));
    REQUIRE(destination.loadFileAsString() == document.toJson());
    REQUIRE(destination.deleteFile());
}

TEST_CASE("Graph JSON preserves parameter precision needed for Cycle parity",
        "[cycle-v2][graph]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "voice",
            "voiceLength",
            "Voice",
            "0.474137931").succeeded());

    const String encoded = GraphSerializer().toJsonString(graph);
    REQUIRE(encoded.contains("\"voiceLength\": 0.474137931"));
    const GraphLoadResult restored = GraphSerializer().loadJsonString(encoded);
    REQUIRE(restored.succeeded());
    REQUIRE(NodeParameterMap(*restored.graph.findNode("voice")).floatValue(
            "voiceLength", 0.f) == Catch::Approx(0.474137931));
}

TEST_CASE("Graph document dirty state follows its save point through history",
        "[cycle-v2][graph][dirty]") {
    const File destination = graphTestOutputFile("cycle-v2-dirty-state");
    NodeGraph graph = NodeGraph::createDemoGraph();
    const String movedNodeId = graph.getNodes().front().id;
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);

    REQUIRE_FALSE(document.isDirty());
    REQUIRE(commands.moveNode(movedNodeId, { 40.f, 40.f }).succeeded());
    REQUIRE(document.isDirty());
    REQUIRE(document.save(destination));
    REQUIRE(destination.existsAsFile());
    REQUIRE_FALSE(document.isDirty());

    REQUIRE(commands.moveNode(movedNodeId, { 80.f, 80.f }).succeeded());
    REQUIRE(document.isDirty());
    REQUIRE(document.undo());
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(document.redo());
    REQUIRE(document.isDirty());

    const GraphLoadResult savedGraph = GraphSerializer().loadJsonString(
            destination.loadFileAsString());
    INFO((savedGraph.issues.empty() ? String() : savedGraph.issues.front().message));
    REQUIRE(savedGraph.succeeded());
    REQUIRE(document.load(destination));
    REQUIRE_FALSE(document.isDirty());
    REQUIRE(destination.deleteFile());
}

TEST_CASE("Graph JSON embeds portable audio resources and node bindings",
        "[cycle-v2][graph][audio-resource]") {
    NodeGraph source;
    source.addNode(GraphNodeFactory().createNode(
            NodeKind::ImpulseResponse,
            "ir",
            {}));
    REQUIRE(source.addAudioResource({
            "audio-1",
            "room.wav",
            48000.0,
            { 0.25f, -1.f, 0.5f, 0.f }
    }));
    REQUIRE(source.bindAudioResource({ "ir", "audio-1", "direct" }));

    const GraphSerializer serializer;
    const String encoded = serializer.toJsonString(source);
    const GraphLoadResult loaded = serializer.loadJsonString(encoded);

    REQUIRE(loaded.succeeded());
    const AudioSampleResource* resource = loaded.graph.findAudioResource("audio-1");
    const NodeAudioResourceBinding* binding = loaded.graph.findAudioResourceBinding("ir");
    REQUIRE(resource != nullptr);
    REQUIRE(resource->name == "room.wav");
    REQUIRE(resource->sampleRate == 48000.0);
    REQUIRE(resource->samples == std::vector<float> { 0.25f, -1.f, 0.5f, 0.f });
    REQUIRE(binding != nullptr);
    REQUIRE(binding->resourceId == "audio-1");
    REQUIRE(binding->mode == "direct");
    REQUIRE(serializer.toJsonString(loaded.graph) == encoded);
}

TEST_CASE("Graph JSON rejects malformed audio resources and dangling bindings",
        "[cycle-v2][graph][audio-resource]") {
    NodeGraph source;
    source.addNode(GraphNodeFactory().createNode(
            NodeKind::ImpulseResponse,
            "ir",
            {}));
    source.addAudioResource({ "audio-1", "room.wav", 48000.0, { 0.25f } });
    source.bindAudioResource({ "ir", "audio-1", "direct" });
    const GraphSerializer serializer;

    SECTION("non-finite sample") {
        var encoded = serializer.writeJSON(source);
        auto* resources = encoded.getProperty("audioResources", {}).getArray();
        REQUIRE(resources != nullptr);
        resources->getReference(0).getProperty("samples", {}).getArray()->set(0, "nan");
        REQUIRE_FALSE(serializer.readJSON(encoded).succeeded());
    }

    SECTION("dangling binding") {
        var encoded = serializer.writeJSON(source);
        auto* resources = encoded.getProperty("audioResources", {}).getArray();
        REQUIRE(resources != nullptr);
        resources->clear();
        REQUIRE_FALSE(serializer.readJSON(encoded).succeeded());
    }

    SECTION("duplicate identity") {
        var encoded = serializer.writeJSON(source);
        auto* resources = encoded.getProperty("audioResources", {}).getArray();
        REQUIRE(resources != nullptr);
        resources->add(resources->getReference(0).clone());
        REQUIRE_FALSE(serializer.readJSON(encoded).succeeded());
    }
}

TEST_CASE("Graph JSON derives immutable node names from definitions", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    REQUIRE_FALSE(nodes->isEmpty());
    nodes->getReference(0).getDynamicObject()->setProperty("title", "Preset Override");

    const GraphLoadResult loaded = serializer.readJSON(encoded);
    REQUIRE(loaded.succeeded());
    REQUIRE(labelForNodeKind(loaded.graph.getNodes().front().kind) == "Voice Context");
    REQUIRE_FALSE(serializer.toJsonString(loaded.graph).contains("\"title\""));
}

TEST_CASE("Graph JSON restores definition-owned structure and typed scalars", "[cycle-v2][graph]") {
    const GraphSerializer serializer;
    const GraphLoadResult loaded = serializer.loadJsonString(
            serializer.toJsonString(NodeGraph::createDemoGraph()));

    REQUIRE(loaded.succeeded());
    const Node* voice = loaded.graph.findNode("voice");
    const Node* mesh = loaded.graph.findNode("waveMesh");
    REQUIRE(voice != nullptr);
    REQUIRE(mesh != nullptr);
    REQUIRE(voice->outputs.size() == 1);
    REQUIRE(voice->outputs.front().domain == PortDomain::DomainContext);
    REQUIRE(mesh->inputs.size() == 5);
    REQUIRE(mesh->inputs[1].purpose == PortPurpose::ScratchAttachment);
    REQUIRE(mesh->model != nullptr);
    REQUIRE(mesh->model->schemaId() == "trimesh");

    const var json = serializer.writeJSON(loaded.graph);
    const auto* nodes = json.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    const var voiceJson = nodes->getReference(0);
    REQUIRE(voiceJson.getProperty("parameters", {}).getProperty("octave", {}).isInt());
    REQUIRE(voiceJson.getProperty("parameters", {}).getProperty("domain", {}).isVoid());
    REQUIRE(voiceJson.getProperty("inputs", {}).isVoid());
}

TEST_CASE("Voice-time scratch overrides round trip as durable typed topology",
        "[cycle-v2][graph][voice-context][scratch][serialization]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ScratchDefaultOverride, "voiceTime", { 40.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", { 280.f, 80.f }));
    REQUIRE(GraphEditor().connect(
            graph,
            { "voiceTime", "scratch", false },
            { "mesh", "scratch", true }).succeeded());

    const GraphSerializer serializer;
    const String encoded = serializer.toJsonString(graph);
    const GraphLoadResult loaded = serializer.loadJsonString(encoded);

    REQUIRE(loaded.succeeded());
    REQUIRE(serializer.toJsonString(loaded.graph) == encoded);
    const Node* overrideNode = loaded.graph.findNode("voiceTime");
    REQUIRE(overrideNode != nullptr);
    REQUIRE(overrideNode->kind == NodeKind::ScratchDefaultOverride);
    REQUIRE(loaded.graph.getEdges().size() == 1);
    REQUIRE(loaded.graph.getEdges().front().connectionKind
            == ConnectionKind::ProcessingAttachment);
    REQUIRE(loaded.graph.getEdges().front().attachmentType
            == AttachmentType::ScratchEnvelope);
}

TEST_CASE("Legacy Envelope purpose migration is canonical and deduplicates attachments",
        "[cycle-v2][graph][envelope][purpose][migration]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Envelope, "legacyControl", {}));
    graph.addEdge({
            "scratchEnv",
            "env",
            "waveMesh",
            "scratch",
            PortDomain::EnvelopeSignal,
            ConnectionKind::ProcessingAttachment,
            AttachmentType::ScratchEnvelope
    });

    GraphSerializer serializer;
    var encoded = serializer.writeJSON(graph);
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    for (auto& node : *nodes) {
        const String id = node.getProperty("id", {}).toString();
        if (id == "env" || id == "scratchEnv" || id == "legacyControl") {
            auto* parameters = node.getProperty("parameters", {}).getDynamicObject();
            parameters->removeProperty("purpose");
            parameters->setProperty("dynamic", true);
        }
    }

    auto* edges = encoded.getProperty("edges", {}).getArray();
    REQUIRE(edges != nullptr);
    const var duplicateEdge = edges->getReference(0).clone();
    edges->add(duplicateEdge);

    const GraphLoadResult loaded = serializer.readJSON(encoded);
    REQUIRE(loaded.succeeded());
    REQUIRE(envelopePurposeFor(*loaded.graph.findNode("env")) == EnvelopePurpose::Volume);
    REQUIRE(envelopePurposeFor(*loaded.graph.findNode("scratchEnv")) == EnvelopePurpose::Scratch);
    REQUIRE(envelopePurposeFor(*loaded.graph.findNode("legacyControl")) == EnvelopePurpose::Control);
    for (const String& id : { "env", "scratchEnv", "legacyControl" }) {
        const Node* envelope = loaded.graph.findNode(id);
        REQUIRE(envelope != nullptr);
        REQUIRE(std::none_of(
                envelope->parameters.begin(),
                envelope->parameters.end(),
                [](const NodeParameter& parameter) {
                    return parameter.id == "dynamic";
                }));
    }

    const auto duplicateCount = std::count_if(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "scratchEnv"
                        && edge.destNodeId == "waveMesh"
                        && edge.destPortId == "scratch";
            });
    REQUIRE(duplicateCount == 1);
    const String canonical = serializer.toJsonString(loaded.graph);
    REQUIRE(serializer.toJsonString(serializer.fromJsonString(canonical)) == canonical);
}

TEST_CASE("Graph JSON discards legacy Voice Context polyphony",
        "[cycle-v2][graph][voice-context][migration]") {
    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    nodes->getReference(0).getProperty("parameters", {})
            .getDynamicObject()->setProperty("voices", 6);

    const GraphLoadResult loaded = serializer.readJSON(encoded);

    REQUIRE(loaded.succeeded());
    const Node* voice = loaded.graph.findNode("voice");
    REQUIRE(voice != nullptr);
    REQUIRE(parameterValueForNode(*voice, "voices").isEmpty());
}

TEST_CASE("Format six migrates explicit Trimesh type and polarity",
        "[cycle-v2][graph][trimesh][migration]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    for (const String& meshId : { String("addMesh"), String("multiplyMesh") }) {
        Node mesh = factory.createNode(NodeKind::TrilinearMesh, meshId, {});
        for (NodeParameter& parameter : mesh.parameters) {
            if (parameter.id == "signalType") {
                parameter.value = "spectralMagnitude";
            }
        }
        graph.addNode(std::move(mesh));
        graph.addEdge({
                "voice", "context", meshId, "context",
                PortDomain::DomainContext, ConnectionKind::Signal
        });
    }
    graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
    graph.addNode(factory.createNode(NodeKind::Multiply, "multiply", {}));
    graph.addEdge({
            "addMesh", "out", "add", "right",
            PortDomain::SpectralMagnitudeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "multiplyMesh", "out", "multiply", "right",
            PortDomain::SpectralMagnitudeSignal, ConnectionKind::Signal
    });

    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(graph);
    encoded.getDynamicObject()->setProperty("formatVersion", 6);
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    for (var& encodedNode : *nodes) {
        auto* node = encodedNode.getDynamicObject();
        auto* parameters = node->getProperty("parameters").getDynamicObject();
        const String nodeId = node->getProperty("id").toString();
        if (nodeId == "voice") {
            parameters->setProperty("domain", "spectral");
        } else if (nodeId == "addMesh" || nodeId == "multiplyMesh") {
            parameters->removeProperty("signalType");
            parameters->removeProperty("polarity");
            parameters->removeProperty("magnitudeMode");
            parameters->setProperty(
                    "spectralMode",
                    nodeId == "addMesh" ? "additive" : "multiplicative");
        }
    }

    const GraphLoadResult loaded = serializer.readJSON(encoded);
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    const Node* voice = loaded.graph.findNode("voice");
    const Node* addMesh = loaded.graph.findNode("addMesh");
    const Node* multiplyMesh = loaded.graph.findNode("multiplyMesh");
    REQUIRE(voice != nullptr);
    REQUIRE(addMesh != nullptr);
    REQUIRE(multiplyMesh != nullptr);
    REQUIRE(parameterValueForNode(*voice, "domain").isEmpty());
    REQUIRE(parameterValueForNode(*addMesh, "signalType") == "spectralMagnitude");
    REQUIRE(parameterValueForNode(*addMesh, "polarity") == "unipolar");
    REQUIRE(parameterValueForNode(*multiplyMesh, "signalType") == "spectralMagnitude");
    REQUIRE(parameterValueForNode(*multiplyMesh, "polarity") == "bipolar");
    REQUIRE(parameterValueForNode(*addMesh, "magnitudeMode") == "spectrum");
    REQUIRE(parameterValueForNode(*multiplyMesh, "magnitudeMode") == "filter");
    REQUIRE(std::none_of(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "voice" && edge.destPortId == "context";
            }));
}

TEST_CASE("Legacy magnitude mode is resolved once through Pan and pass-through arithmetic",
        "[cycle-v2][graph][migration][transfer]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "signalType", "Signal Type", "spectralMagnitude").succeeded());
    graph.addNode(factory.createNode(NodeKind::SpectralLayer, "pan", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "pass", {}));
    graph.addNode(factory.createNode(NodeKind::Multiply, "multiply", {}));
    const auto domain = PortDomain::SpectralMagnitudeSignal;
    graph.addEdge({ "mesh", "out", "pan", "in", domain });
    graph.addEdge({ "pan", "out", "pass", "left", domain });
    graph.addEdge({ "pass", "out", "multiply", "right", domain });

    String expected = "filter";
    SECTION("A lone Multiply consumer uses Filter") {}
    SECTION("Mixed legacy consumers use Spectrum regardless of edge order") {
        graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
        graph.addEdge({ "mesh", "out", "add", "right", domain });
        expected = "spectrum";
    }

    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(graph);
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    for (var& node : *nodes) {
        if (node.getProperty("id", {}) == "mesh") {
            node.getProperty("parameters", {}).getDynamicObject()->removeProperty("magnitudeMode");
        }
    }
    const auto loaded = serializer.readJSON(encoded);
    REQUIRE(loaded.succeeded());
    const auto* mesh = loaded.graph.findNode("mesh");
    REQUIRE(mesh != nullptr);
    REQUIRE(parameterValueForNode(*mesh, "magnitudeMode") == expected);
}

TEST_CASE("Graph JSON migrates legacy Pan range to its spectral Trimesh",
        "[cycle-v2][graph][migration][pan]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "base", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::SpectralLayer, "pan", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "operation", {}));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "base",
            "signalType",
            "Signal Type",
            "spectralMagnitude").succeeded());
    graph.addEdge({
            "base", "out", "operation", "left", PortDomain::SpectralMagnitudeSignal
    });
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "mesh",
            "signalType",
            "Signal Type",
            "spectralMagnitude").succeeded());
    graph.addEdge({
            "mesh", "out", "pan", "in", PortDomain::SpectralMagnitudeSignal
    });
    graph.addEdge({
            "pan", "out", "operation", "right", PortDomain::SpectralMagnitudeSignal
    });
    graph.addEdge({
            "operation", "out", "ifft", "mag", PortDomain::SpectralMagnitudeSignal
    });

    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(graph);
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    REQUIRE(nodes != nullptr);
    const auto pan = std::find_if(nodes->begin(), nodes->end(), [](const var& node) {
        return node.getProperty("id", {}).toString() == "pan";
    });
    REQUIRE(pan != nodes->end());
    auto* parameters = pan->getProperty("parameters", {}).getDynamicObject();
    REQUIRE(parameters != nullptr);
    parameters->setProperty("range", 0.75);
    parameters->setProperty("mode", "multiplicative");

    const GraphLoadResult loaded = serializer.readJSON(encoded);

    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    const Node* loadedPan = loaded.graph.findNode("pan");
    const Node* loadedMesh = loaded.graph.findNode("mesh");
    REQUIRE(loadedPan != nullptr);
    REQUIRE(loadedMesh != nullptr);
    REQUIRE(parameterValueForNode(*loadedPan, "range").isEmpty());
    REQUIRE(parameterValueForNode(*loadedPan, "mode").isEmpty());
    REQUIRE(NodeParameterMap(*loadedMesh).floatValue("range", 0.f)
            == Catch::Approx(0.75f));

    const auto configuration = NodeDspConfigurationFactory().create(
            AudioModuleRole::MeshSource,
            loadedMesh->parameters,
            loadedMesh->model,
            {},
            &loaded.graph,
            loadedMesh->id);
    const auto spectral = std::dynamic_pointer_cast<const TrimeshConfiguration>(configuration);
    REQUIRE(spectral != nullptr);
    REQUIRE_FALSE(spectral->bipolar);
}

TEST_CASE("Graph JSON migrates pre-typed format two edge metadata",
        "[cycle-v2][graph][migration]") {
    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* edges = encoded.getProperty("edges", {}).getArray();
    REQUIRE(edges != nullptr);
    for (var& edge : *edges) {
        auto* object = edge.getDynamicObject();
        REQUIRE(object != nullptr);
        object->removeProperty("attachmentType");
        if (object->getProperty("connectionKind").toString() == "signal") {
            object->removeProperty("connectionKind");
        }
    }

    const GraphLoadResult loaded = serializer.readJSON(encoded);

    REQUIRE(loaded.succeeded());
    REQUIRE(GraphValidator().isValid(loaded.graph));
    REQUIRE(serializer.toJsonString(loaded.graph).contains("\"attachmentType\""));
}

TEST_CASE("Legacy graph formats are rejected after direct Guide resource conversion",
        "[cycle-v2][graph][serialization][voice-context]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationTriple, "triple", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    REQUIRE(GraphEditor().connect(
            graph,
            { "triple", "modulation", false },
            { "voice", "modulation", true }).succeeded());
    const GraphSerializer serializer;
    var encoded = serializer.writeJSON(graph);
    encoded.getDynamicObject()->setProperty("formatVersion", 1);
    auto* edges = encoded.getProperty("edges", {}).getArray();
    REQUIRE(edges != nullptr);
    REQUIRE(edges->size() == 1);
    auto* edge = edges->getReference(0).getDynamicObject();
    REQUIRE(edge != nullptr);
    edge->removeProperty("connectionKind");
    edge->removeProperty("attachmentType");

    const GraphLoadResult loaded = serializer.readJSON(encoded);

    REQUIRE_FALSE(loaded.succeeded());
    REQUIRE_FALSE(loaded.issues.empty());
}

TEST_CASE("Graph JSON persists authored port side overrides", "[cycle-v2][graph][layout]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    Node* add = NodeGraphTestAccess::findNodeForEditing(graph, "addMag");
    REQUIRE(add != nullptr);
    add->inputs[0].side = PortSide::Top;
    add->inputs[1].side = PortSide::Bottom;
    add->outputs[0].side = PortSide::Top;

    const GraphSerializer serializer;
    const String encoded = serializer.toJsonString(graph);
    REQUIRE(encoded.contains("\"portSides\""));
    const GraphLoadResult loaded = serializer.loadJsonString(encoded);
    REQUIRE(loaded.succeeded());
    const Node* restored = loaded.graph.findNode("addMag");
    REQUIRE(restored != nullptr);
    REQUIRE(restored->inputs[0].side == PortSide::Top);
    REQUIRE(restored->inputs[1].side == PortSide::Bottom);
    REQUIRE(restored->outputs[0].side == PortSide::Top);
    REQUIRE(serializer.toJsonString(loaded.graph) == encoded);

    var malformed = serializer.writeJSON(graph);
    auto* nodes = malformed.getProperty("nodes", {}).getArray();
    auto found = std::find_if(nodes->begin(), nodes->end(), [](const var& node) {
        return node.getProperty("id", {}).toString() == "addMag";
    });
    REQUIRE(found != nodes->end());
    found->getProperty("portSides", {}).getDynamicObject()
            ->getProperty("inputs").getDynamicObject()
            ->setProperty("missing", "left");
    REQUIRE_FALSE(serializer.readJSON(malformed).succeeded());
}

TEST_CASE("Graph JSON excludes application utility layout",
        "[cycle-v2][graph][serialization][keyboard]") {
    const String encoded = GraphSerializer().toJsonString(NodeGraph::createDemoGraph());
    REQUIRE_FALSE(encoded.contains("\"presentation\""));
    REQUIRE_FALSE(encoded.contains("\"performanceKeyboardBounds\""));
}

TEST_CASE("A Trimesh vertex edit has a localized canonical JSON diff", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    NodeGraph graph;
    graph.addNode(TestSupport::populatedTrimesh("waveMesh"));
    const String before = serializer.toJsonString(graph);
    const auto current = std::dynamic_pointer_cast<const TrimeshNodeModelState>(
            graph.findNode("waveMesh")->model);
    REQUIRE(current != nullptr);

    Mesh edited;
    edited.deepCopy(&current->mesh());
    REQUIRE_FALSE(edited.getVerts().empty());
    edited.getVerts().front()->values[Vertex::Amp] += 0.01f;
    REQUIRE(graph.replaceNodeModel(
            "waveMesh",
            TrimeshNodeModelState::copyOf(edited, 2)));
    edited.destroy();

    const StringArray beforeLines = StringArray::fromLines(before);
    const StringArray afterLines = StringArray::fromLines(serializer.toJsonString(graph));
    REQUIRE(beforeLines.size() == afterLines.size());
    int changedLines = 0;
    for (int index = 0; index < beforeLines.size(); ++index) {
        changedLines += beforeLines[index] != afterLines[index] ? 1 : 0;
    }
    REQUIRE(changedLines == 2);
}

TEST_CASE("Graph JSON rounds floats and compacts shallow objects", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    GraphLoadResult fixture = serializer.loadJsonString(
            resource("with-spies.cyclegraph").loadFileAsString());
    REQUIRE(fixture.succeeded());
    NodeGraph graph = std::move(fixture.graph);
    const auto current = std::dynamic_pointer_cast<const TrimeshNodeModelState>(
            graph.findNode("waveMesh")->model);
    REQUIRE(current != nullptr);

    Mesh edited;
    edited.deepCopy(&current->mesh());
    REQUIRE(edited.getVerts().size() >= 2);
    edited.getVerts().front()->values[Vertex::Amp] = 1.149999976158142f;
    constexpr float preciseAmplitude = 0.123456789f;
    edited.getVerts()[1]->values[Vertex::Amp] = preciseAmplitude;
    REQUIRE(graph.replaceNodeModel(
            "waveMesh",
            TrimeshNodeModelState::copyOf(edited, 2)));
    edited.destroy();

    const String encoded = serializer.toJsonString(graph);
    REQUIRE(encoded.contains("\"amp\": 1.15"));
    REQUIRE(encoded.contains("\"amp\": 0.12345679"));
    REQUIRE_FALSE(encoded.contains("1.149999976158142"));
    REQUIRE(encoded.contains("{ \"time\":"));
    REQUIRE(encoded.contains("\"vertexIds\": [ 0, 1, 2, 3, 4, 5, 6, 7 ]"));

    const auto loaded = serializer.loadJsonString(encoded);
    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.graph.findNode("waveMesh") != nullptr);
    const auto restored = std::dynamic_pointer_cast<const TrimeshNodeModelState>(
            loaded.graph.findNode("waveMesh")->model);
    REQUIRE(restored != nullptr);
    REQUIRE(restored->mesh().getVerts()[1]->values[Vertex::Amp]
            == preciseAmplitude);
}

TEST_CASE("Graph JSON rejects unsupported, unknown, and legacy input atomically", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    REQUIRE(serializer.loadJsonString("<cycleV2Graph/>").issues.front().code
            == GraphLoadCode::InvalidJson);

    var valid = serializer.writeJSON(NodeGraph::createDemoGraph());
    valid.getDynamicObject()->setProperty("formatVersion", 99);
    REQUIRE(serializer.readJSON(valid).issues.front().code == GraphLoadCode::UnsupportedVersion);

    valid = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = valid.getProperty("nodes", {}).getArray();
    nodes->getReference(0).getDynamicObject()->setProperty("kind", "not-installed");
    const GraphLoadResult unknown = serializer.readJSON(valid);
    REQUIRE_FALSE(unknown.succeeded());
    REQUIRE(unknown.graph.getNodes().empty());
    REQUIRE(unknown.issues.front().code == GraphLoadCode::UnknownNodeType);
}

TEST_CASE("Graph JSON rejects malformed models without partial adoption", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    var& mesh = nodes->getReference(1);
    mesh.getProperty("model", {}).getDynamicObject()->setProperty("version", 999);

    const GraphLoadResult result = serializer.readJSON(encoded);
    REQUIRE_FALSE(result.succeeded());
    REQUIRE(result.graph.getNodes().empty());
    REQUIRE(result.issues.front().code == GraphLoadCode::InvalidModel);
}

TEST_CASE("Graph JSON reports duplicate identities non-finite values and invalid addresses atomically",
        "[cycle-v2][graph]") {
    GraphSerializer serializer;

    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    nodes->getReference(1).getDynamicObject()->setProperty(
            "id", nodes->getReference(0).getProperty("id", {}));
    GraphLoadResult result = serializer.readJSON(encoded);
    REQUIRE(result.issues.front().code == GraphLoadCode::DuplicateIdentity);
    REQUIRE(result.graph.getNodes().empty());

    encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    nodes = encoded.getProperty("nodes", {}).getArray();
    nodes->getReference(0).getProperty("position", {}).getDynamicObject()->setProperty(
            "x", std::numeric_limits<double>::infinity());
    result = serializer.readJSON(encoded);
    REQUIRE(result.issues.front().code == GraphLoadCode::InvalidSchema);
    REQUIRE(result.graph.getNodes().empty());

    encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* edges = encoded.getProperty("edges", {}).getArray();
    edges->getReference(0).getDynamicObject()->setProperty("sourcePortId", "missing");
    result = serializer.readJSON(encoded);
    REQUIRE(result.issues.front().code == GraphLoadCode::InvalidGraph);
    REQUIRE(result.graph.getNodes().empty());
}

TEST_CASE("Graph JSON rejects incomplete model arrays", "[cycle-v2][graph]") {
    GraphSerializer serializer;
    var encoded = serializer.writeJSON(NodeGraph::createDemoGraph());
    auto* nodes = encoded.getProperty("nodes", {}).getArray();
    var& meshNode = nodes->getReference(1);
    meshNode.getProperty("model", {}).getProperty("mesh", {})
            .getDynamicObject()->removeProperty("vertices");

    const GraphLoadResult result = serializer.readJSON(encoded);
    REQUIRE(result.issues.front().code == GraphLoadCode::InvalidModel);
    REQUIRE(result.graph.getNodes().empty());
}

TEST_CASE("Every shipped graph is canonical JSON and compiles", "[cycle-v2][graph]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    Array<File> graphs {
            contentPreset("african-horn.cyclegraph"),
            contentPreset("alto-sax.cyclegraph"),
            contentPreset("baroque-flute.cyclegraph"),
            contentPreset("stengah.cyclegraph"),
            resource("default.cyclegraph"),
            resource("fft-sawtooth.cyclegraph"),
            resource("with-spies.cyclegraph")
    };

    for (const File& file : graphs) {
        const String name = file.getFileName();
        REQUIRE(file.existsAsFile());
        const String encoded = file.loadFileAsString();
        const GraphLoadResult loaded = GraphSerializer().loadJsonString(encoded);
        INFO(name << ": " << (loaded.issues.empty() ? String() : loaded.issues.front().message));
        REQUIRE(loaded.succeeded());
        REQUIRE(GraphValidator().isValid(loaded.graph));
        REQUIRE(GraphCompiler().compile(loaded.graph).succeeded());
        const String canonical = GraphSerializer().toJsonString(
                loaded.graph, loaded.presentation);
        REQUIRE(GraphSerializer().loadJsonString(canonical).succeeded());
        if (encoded != canonical) {
            FAIL(name + " is not canonical JSON");
        }
        REQUIRE_FALSE(encoded.contains("\"title\""));
        REQUIRE_FALSE(encoded.contains("&quot;"));
        REQUIRE_FALSE(encoded.contains("mesh.topology"));
        REQUIRE_FALSE(encoded.contains("curve.modelSnapshot"));
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Legacy preset ports omit disabled effects and preserve delay controls",
          "[cycle-v2][graph][presets]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphSerializer serializer;
    const NodeGraph african = serializer.fromJsonString(
            contentPreset("african-horn.cyclegraph").loadFileAsString());
    const NodeGraph baroque = serializer.fromJsonString(
            contentPreset("baroque-flute.cyclegraph").loadFileAsString());
    const NodeGraph stengah = serializer.fromJsonString(
            contentPreset("stengah.cyclegraph").loadFileAsString());

    for (const NodeGraph* graph : { &african, &baroque, &stengah }) {
        for (const Node& node : graph->getNodes()) {
            if (node.kind != NodeKind::Envelope) {
                REQUIRE(parameterValueForNode(node, "enabled") != "0");
            }
        }
        const auto modulationEdges = std::count_if(
                graph->getEdges().begin(),
                graph->getEdges().end(),
                [](const Edge& edge) {
                    return edge.sourceNodeId == "morph";
                });
        REQUIRE(modulationEdges == 1);
        const auto modulationAttachment = std::find_if(
                graph->getEdges().begin(),
                graph->getEdges().end(),
                [](const Edge& edge) {
                    return edge.sourceNodeId == "morph"
                            && edge.sourcePortId == "modulation"
                            && edge.destNodeId == "voice"
                            && edge.destPortId == "modulation";
                });
        REQUIRE(modulationAttachment != graph->getEdges().end());
        REQUIRE(modulationAttachment->connectionKind
                == ConnectionKind::ConfigurationAttachment);
        REQUIRE(modulationAttachment->attachmentType
                == AttachmentType::ModulationTriple);
    }

    REQUIRE(african.findNode("waveshaper") == nullptr);
    REQUIRE(african.findNode("impulseResponse") == nullptr);
    REQUIRE(african.findNode("equalizer") == nullptr);
    REQUIRE(african.findNode("reverb") == nullptr);
    REQUIRE(stengah.findNode("reverb") == nullptr);
    REQUIRE(baroque.findNode("scratchEnvelope") != nullptr);
    REQUIRE(stengah.findNode("pitchEnvelope") != nullptr);
    REQUIRE(parameterValueForNode(
            *baroque.findNode("scratchEnvelope"), "enabled") == "0");
    REQUIRE(parameterValueForNode(
            *stengah.findNode("pitchEnvelope"), "enabled") == "0");

    const Node* africanDelay = african.findNode("delay");
    const Node* baroqueDelay = baroque.findNode("delay");
    const Node* stengahDelay = stengah.findNode("delay");
    REQUIRE(africanDelay != nullptr);
    REQUIRE(baroqueDelay != nullptr);
    REQUIRE(stengahDelay != nullptr);
    REQUIRE(parameterValueForNode(*africanDelay, "spin") == "0.692");
    REQUIRE(parameterValueForNode(*baroqueDelay, "time") == "0.5");
    REQUIRE(parameterValueForNode(*baroqueDelay, "feedback") == "0.5");
    REQUIRE(parameterValueForNode(*baroqueDelay, "spinIters") == "0.5");
    REQUIRE(parameterValueForNode(*baroqueDelay, "spin") == "0.5");
    REQUIRE(parameterValueForNode(*baroqueDelay, "wet") == "0.5");
    REQUIRE(parameterValueForNode(*stengahDelay, "time") == "0.584");
    REQUIRE(parameterValueForNode(*stengahDelay, "spinIters") == "0.644");
    REQUIRE(parameterValueForNode(*stengahDelay, "spin") == "0.976");
    REQUIRE(parameterValueForNode(*stengahDelay, "wet") == "0.7");
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Astral retains the canonical spectral and Envelope control graph",
        "[cycle-v2][graph][presets][astral]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            contentPreset("astral.cyclegraph").loadFileAsString());
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    REQUIRE(GraphCompiler().compile(loaded.graph).succeeded());

    const Node* morph = loaded.graph.findNode("morph");
    const Node* magnitude1 = loaded.graph.findNode("magnitudeLayer1");
    const Node* magnitude2 = loaded.graph.findNode("magnitudeLayer2");
    const Node* phaseProcess = loaded.graph.findNode("phaseLayer1Process");
    const Node* output = loaded.graph.findNode("output");
    REQUIRE(morph != nullptr);
    REQUIRE(magnitude1 != nullptr);
    REQUIRE(magnitude2 != nullptr);
    REQUIRE(phaseProcess != nullptr);
    REQUIRE(loaded.graph.findNode("legacyEnvelopeMorph") == nullptr);
    REQUIRE(output != nullptr);
    REQUIRE(NodeParameterMap(*morph).stringValue("blueSource") == "inverseVelocity");
    REQUIRE(NodeParameterMap(*magnitude1).stringValue("signalType")
            == "spectralMagnitude");
    REQUIRE(NodeParameterMap(*magnitude1).stringValue("polarity") == "unipolar");
    REQUIRE(NodeParameterMap(*magnitude2).stringValue("signalType")
            == "spectralMagnitude");
    REQUIRE(NodeParameterMap(*magnitude2).stringValue("polarity") == "bipolar");
    REQUIRE(NodeParameterMap(*phaseProcess).floatValue("pan", 0.f)
            == Catch::Approx(0.75f));
    REQUIRE(NodeParameterMap(*output).floatValue("gain", 0.f)
            == Catch::Approx(0.442748092f));
    const auto envelopeMorphEdges = std::count_if(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "legacyEnvelopeMorph";
            });
    REQUIRE(envelopeMorphEdges == 0);
    REQUIRE(std::any_of(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "phaseLayer1Process"
                        && edge.destNodeId == "ifft"
                        && edge.destPortId == "phase";
            }));
    REQUIRE(loaded.graph.findNode("magnitudeOp1") == nullptr);
    REQUIRE(loaded.graph.findNode("pan") == nullptr);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Astral 3 loads as a valid factory graph",
        "[cycle-v2][graph][presets][astral]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            contentPreset("astral-3.cyclegraph").loadFileAsString());
    for (const auto& issue : loaded.issues) {
        UNSCOPED_INFO(issue.message);
    }
    REQUIRE(loaded.succeeded());
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Accoustic retains its canonical spectral and global effect graph",
        "[cycle-v2][graph][presets][accoustic]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            contentPreset("accoustic.cyclegraph").loadFileAsString());
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    REQUIRE(GraphCompiler().compile(loaded.graph).succeeded());

    const Node* voice = loaded.graph.findNode("voice");
    const Node* magnitude1 = loaded.graph.findNode("magnitudeLayer1");
    const Node* magnitude2 = loaded.graph.findNode("magnitudeLayer2");
    const Node* impulseResponse = loaded.graph.findNode("impulseResponse");
    const Node* reverb = loaded.graph.findNode("reverb");
    const Node* output = loaded.graph.findNode("output");
    REQUIRE(voice != nullptr);
    REQUIRE(magnitude1 != nullptr);
    REQUIRE(magnitude2 != nullptr);
    REQUIRE(impulseResponse != nullptr);
    REQUIRE(reverb != nullptr);
    REQUIRE(output != nullptr);
    REQUIRE(loaded.graph.findNode("legacyEnvelopeMorph") == nullptr);
    REQUIRE(NodeParameterMap(*voice).intValue("octave", 0) == 1);
    REQUIRE(NodeParameterMap(*magnitude1).stringValue("signalType")
            == "spectralMagnitude");
    REQUIRE(NodeParameterMap(*magnitude1).stringValue("polarity") == "unipolar");
    REQUIRE(NodeParameterMap(*magnitude2).stringValue("signalType")
            == "spectralMagnitude");
    REQUIRE(NodeParameterMap(*magnitude2).stringValue("polarity") == "bipolar");
    REQUIRE(NodeParameterMap(*impulseResponse).floatValue("size", 0.f)
            == Catch::Approx(2.f / 7.f));
    REQUIRE(NodeParameterMap(*reverb).floatValue("size", 0.f)
            == Catch::Approx(0.112000003f));
    REQUIRE(NodeParameterMap(*output).floatValue("gain", 0.f)
            == Catch::Approx(0.557251908f));

    const auto hasEdge = [&](const String& source, const String& destination) {
        return std::any_of(
                loaded.graph.getEdges().begin(),
                loaded.graph.getEdges().end(),
                [&](const Edge& edge) {
                    return edge.sourceNodeId == source
                            && edge.destNodeId == destination;
                });
    };
    REQUIRE(hasEdge("volumeMultiply", "voiceOutput"));
    REQUIRE(hasEdge("globalInput", "impulseResponse"));
    REQUIRE(hasEdge("reverb", "output"));
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("African Horn keeps its populated mesh path in the time domain",
        "[cycle-v2][graph][presets]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const String encoded = contentPreset("african-horn.cyclegraph").loadFileAsString();
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(encoded);
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    const String migrated = GraphSerializer().toJsonString(loaded.graph);
    REQUIRE(GraphSerializer().loadJsonString(migrated).succeeded());
    REQUIRE(loaded.graph.findNode("fft") == nullptr);
    REQUIRE(loaded.graph.findNode("ifft") == nullptr);
    REQUIRE(loaded.graph.findNode("magnitudeLayer1") == nullptr);
    REQUIRE(loaded.graph.findNode("phaseLayer1") == nullptr);

    const auto directTimePath = std::find_if(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "timeAdd1"
                        && edge.sourcePortId == "out"
                        && edge.destNodeId == "volumeMultiply"
                        && edge.destPortId == "left";
            });
    REQUIRE(directTimePath != loaded.graph.getEdges().end());
    REQUIRE(std::any_of(
            loaded.graph.getEdges().begin(),
            loaded.graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "volumeMultiply"
                        && edge.sourcePortId == "out"
                        && edge.destNodeId == "voiceOutput"
                        && edge.destPortId == "time";
            }));

    const auto guideAssignments = std::count_if(
            loaded.graph.getGuideAssignments().begin(),
            loaded.graph.getGuideAssignments().end(),
            [](const GuideCurveAssignment& assignment) {
                return assignment.guideId == "guide1"
                        && assignment.targetNodeId == "timeLayer2";
            });
    REQUIRE(guideAssignments == 2);
    for (const int cube : { 2, 3 }) {
        const String destination = "guide.cube." + String(cube) + ".phase";
        REQUIRE(hasGuideAssignment(loaded.graph, "guide1", "timeLayer2", destination));
    }

    const GraphCompileResult compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    const GraphAudioResult audio = GraphAudioExecutor().process(
            loaded.graph,
            compiled.plan,
            128);
    REQUIRE(std::any_of(
            audio.output.block.samples.begin(),
            audio.output.block.samples.end(),
            [](float sample) {
                return std::abs(sample) > 0.001f;
            }));

    for (const String& nodeId : { String("timeLayer1"), String("timeLayer2") }) {
        const Node* node = loaded.graph.findNode(nodeId);
        REQUIRE(node != nullptr);
        const auto model = std::dynamic_pointer_cast<const TrimeshNodeModelState>(node->model);
        REQUIRE(model != nullptr);
        REQUIRE(model->mesh().getNumVerts() > 0);
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Baroque Flute preserves every authored guide assignment",
          "[cycle-v2][graph][presets][guides]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const NodeGraph graph = GraphSerializer().fromJsonString(
            contentPreset("baroque-flute.cyclegraph").loadFileAsString());
    for (const int cube : { 1, 3, 4, 5, 6 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide2", "magnitudeLayer1", "guide.cube." + String(cube) + ".amp"));
    }
    for (const int cube : { 1, 4 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide4", "magnitudeLayer2", "guide.cube." + String(cube) + ".amp"));
    }
    for (const int cube : { 0, 2 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide1", "magnitudeLayer3", "guide.cube." + String(cube) + ".time"));
    }
    for (const int cube : { 0, 1 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide1", "phaseLayer1", "guide.cube." + String(cube) + ".time"));
    }

    const GraphCompileResult compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(preparedGuideAssignmentCount(compiled) == 11);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Alto Sax preserves every authored guide assignment",
          "[cycle-v2][graph][presets][guides]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const NodeGraph graph = GraphSerializer().fromJsonString(
            contentPreset("alto-sax.cyclegraph").loadFileAsString());
    REQUIRE(hasGuideAssignment(graph, "guide3", "timeLayer1", "guide.cube.2.phase"));
    REQUIRE(hasGuideAssignment(graph, "guide3", "timeLayer1", "guide.cube.3.phase"));
    REQUIRE(hasGuideAssignment(graph, "guide2", "timeLayer1", "guide.cube.3.amp"));
    REQUIRE(hasGuideAssignment(graph, "guide1", "timeLayer1", "guide.cube.4.amp"));
    REQUIRE(hasGuideAssignment(graph, "guide2", "timeLayer1", "guide.cube.5.amp"));
    REQUIRE(hasGuideAssignment(graph, "guide4", "magnitudeLayer1", "guide.cube.0.amp"));
    REQUIRE(hasGuideAssignment(graph, "guide3", "magnitudeLayer1", "guide.cube.2.phase"));
    for (const int cube : { 3, 4, 5, 6, 7, 8, 9 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide4", "magnitudeLayer1", "guide.cube." + String(cube) + ".amp"));
    }
    for (const int cube : { 10, 11, 12 }) {
        REQUIRE(hasGuideAssignment(
                graph, "guide3", "magnitudeLayer1", "guide.cube." + String(cube) + ".phase"));
    }

    const GraphCompileResult compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(preparedGuideAssignmentCount(compiled) == 17);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Stengah starts from its populated spectral layers", "[cycle-v2][graph][presets]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            contentPreset("stengah.cyclegraph").loadFileAsString());
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());

    const Node* voice = loaded.graph.findNode("voice");
    REQUIRE(voice != nullptr);
    REQUIRE(parameterValueForNode(*voice, "domain").isEmpty());
    REQUIRE(loaded.graph.findNode("timeLayer1") == nullptr);
    REQUIRE(loaded.graph.findNode("fft") == nullptr);
    REQUIRE(loaded.graph.findNode("magnitudeOp1") == nullptr);
    REQUIRE(loaded.graph.findNode("phaseOp1") == nullptr);

    const auto hasEdge = [&loaded](const String& sourceNodeId,
                                   const String& sourcePortId,
                                   const String& destNodeId,
                                   const String& destPortId) {
        return std::any_of(loaded.graph.getEdges().begin(), loaded.graph.getEdges().end(),
                [&](const Edge& edge) {
                    return edge.sourceNodeId == sourceNodeId
                            && edge.sourcePortId == sourcePortId
                            && edge.destNodeId == destNodeId
                            && edge.destPortId == destPortId;
                });
    };
    REQUIRE_FALSE(hasEdge("voice", "context", "magnitudeLayer1", "context"));
    REQUIRE_FALSE(hasEdge("voice", "context", "phaseLayer1", "context"));
    REQUIRE_FALSE(hasEdge("voice", "context", "phaseLayer2", "context"));
    REQUIRE(hasEdge("scratchEnvelope", "env", "voice", "scratch"));
    REQUIRE(hasGuideAssignment(loaded.graph, "guide1", "phaseLayer1", "guide.cube.0.amp"));
    REQUIRE(hasGuideAssignment(loaded.graph, "guide1", "phaseLayer2", "guide.cube.4.phase"));
    REQUIRE(hasEdge("magnitudeLayer1", "out", "ifft", "mag"));
    REQUIRE(hasEdge("phaseLayer1", "out", "phaseLayer1Process", "in"));
    REQUIRE(hasEdge("phaseLayer1Process", "out", "phaseOp2", "left"));
    REQUIRE(hasEdge("phaseLayer2", "out", "phaseLayer2Process", "in"));
    REQUIRE(hasEdge("phaseLayer2Process", "out", "phaseOp2", "right"));

    const Node* phaseLayer1 = loaded.graph.findNode("phaseLayer1");
    const Node* phaseLayer2 = loaded.graph.findNode("phaseLayer2");
    const Node* phaseLayerProcess1 = loaded.graph.findNode("phaseLayer1Process");
    const Node* phaseLayerProcess2 = loaded.graph.findNode("phaseLayer2Process");
    REQUIRE(phaseLayer1 != nullptr);
    REQUIRE(phaseLayer2 != nullptr);
    REQUIRE(NodeParameterMap(*phaseLayer1).stringValue("signalType")
            == "spectralPhase");
    REQUIRE(NodeParameterMap(*phaseLayer2).stringValue("signalType")
            == "spectralPhase");
    REQUIRE(phaseLayerProcess1 != nullptr);
    REQUIRE(phaseLayerProcess2 != nullptr);
    REQUIRE(parameterValueForNode(*phaseLayerProcess1, "pan") == "1");
    REQUIRE(NodeParameterMap(*phaseLayer1).floatValue("range", 0.f)
            == Catch::Approx(0.6f));
    REQUIRE(parameterValueForNode(*phaseLayerProcess2, "pan") == "0");
    REQUIRE(NodeParameterMap(*phaseLayer2).floatValue("range", 0.f)
            == Catch::Approx(0.575f));
    const Node* magnitudeLayer1 = loaded.graph.findNode("magnitudeLayer1");
    REQUIRE(magnitudeLayer1 != nullptr);
    REQUIRE(NodeParameterMap(*magnitudeLayer1).stringValue("signalType")
            == "spectralMagnitude");
    REQUIRE(loaded.graph.findNode("magnitudeLayer1Process") == nullptr);
    REQUIRE(NodeParameterMap(*magnitudeLayer1).floatValue("range", 0.f)
            == Catch::Approx(0.625f));
    const auto phaseModel1 = std::dynamic_pointer_cast<const TrimeshNodeModelState>(phaseLayer1->model);
    const auto phaseModel2 = std::dynamic_pointer_cast<const TrimeshNodeModelState>(phaseLayer2->model);
    REQUIRE(phaseModel1 != nullptr);
    REQUIRE(phaseModel2 != nullptr);
    std::vector<VertCube*> phaseCubes1;
    std::vector<VertCube*> phaseCubes2;
    phaseModel1->mesh().copyElements(phaseCubes1);
    phaseModel2->mesh().copyElements(phaseCubes2);
    REQUIRE(phaseCubes1.size() > 0);
    REQUIRE(phaseCubes2.size() > 4);
    REQUIRE(phaseCubes1[0]->guideCurveChans[Vertex::Amp] == 0);
    REQUIRE(phaseCubes2[4]->guideCurveChans[Vertex::Phase] == 0);
    REQUIRE(loaded.graph.findGuideCurve("guide1") != nullptr);
    REQUIRE(loaded.graph.findGuideCurve("guide2") == nullptr);

    const Node* waveshaper = loaded.graph.findNode("waveshaper");
    REQUIRE(waveshaper != nullptr);
    const auto waveshaperModel = std::dynamic_pointer_cast<const CurveNodeModelState>(waveshaper->model);
    REQUIRE(waveshaperModel != nullptr);
    REQUIRE(waveshaperModel->flatCurve() != nullptr);
    REQUIRE(waveshaperModel->flatCurve()->getVertices().size() == 6);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Transform nodes compact legacy diagram widths when loading",
        "[cycle-v2][serialization][transform-icons]") {
    NodeGraph graph;
    for (const auto kind : { NodeKind::Fft, NodeKind::Ifft }) {
        const String id = kind == NodeKind::Fft ? "fft" : "ifft";
        auto node = GraphNodeFactory().createNode(kind, id, { 100.f, 200.f });
        REQUIRE(node.bounds.getWidth() == 144.f);
        node.bounds.setWidth(278.f);
        graph.addNode(std::move(node));
    }
    GraphSerializer serializer;
    const auto loaded = serializer.loadJsonString(serializer.toJsonString(graph));
    REQUIRE(loaded.succeeded());
    for (const String id : { String("fft"), String("ifft") }) {
        const auto* node = loaded.graph.findNode(id);
        REQUIRE(node != nullptr);
        REQUIRE(node->bounds == Rectangle<float>(100.f, 200.f, 144.f, 142.f));
    }
    const auto reloaded = serializer.loadJsonString(serializer.toJsonString(loaded.graph));
    REQUIRE(reloaded.succeeded());
    REQUIRE(serializer.toJsonString(reloaded.graph) == serializer.toJsonString(loaded.graph));
}

TEST_CASE("Unison width matches Envelope and preserves legacy right edges",
        "[cycle-v2][serialization][unison][regression]") {
    NodeGraph graph;
    const Node envelope = GraphNodeFactory().createNode(
            NodeKind::Envelope, "envelope", { 40.f, 50.f });
    const Node unison = GraphNodeFactory().createNode(
            NodeKind::Unison, "unison", { 100.f, 200.f });
    REQUIRE(unison.bounds.getWidth() == Catch::Approx(envelope.bounds.getWidth()));
    REQUIRE(unison.bounds.getWidth() == Catch::Approx(295.2f));
    graph.addNode(envelope);
    graph.addNode(unison);

    GraphSerializer serializer;
    var legacy = serializer.writeJSON(graph);
    legacy.getDynamicObject()->removeProperty("unisonWidthLayoutVersion");
    const auto loaded = serializer.readJSON(legacy);
    INFO((loaded.issues.empty() ? String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    const auto* restored = loaded.graph.findNode("unison");
    REQUIRE(restored != nullptr);
    REQUIRE(restored->bounds.getX() == Catch::Approx(60.8f));
    REQUIRE(restored->bounds.getRight() == Catch::Approx(356.f));

    const auto reloaded = serializer.loadJsonString(serializer.toJsonString(loaded.graph));
    REQUIRE(reloaded.succeeded());
    REQUIRE(reloaded.graph.findNode("unison")->bounds.getX()
            == Catch::Approx(restored->bounds.getX()));
}

TEST_CASE("Voice Context preset sources follow port order without overlap",
        "[cycle-v2][graph][presets][voice-context][regression]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    for (const String name : { String("nordic-1.cyclegraph"),
                               String("honerism-3.cyclegraph"),
                               String("old/ooh-aah.cyclegraph") }) {
        const auto loaded = GraphSerializer().loadJsonString(
                contentPreset(name).loadFileAsString());
        INFO(name + ": " + (loaded.issues.empty()
                ? String() : loaded.issues.front().message));
        REQUIRE(loaded.succeeded());

        auto source = [&](const String& portId) -> const Node* {
            for (const auto& edge : loaded.graph.getEdges()) {
                if (edge.destNodeId == "voice" && edge.destPortId == portId) {
                    return loaded.graph.findNode(edge.sourceNodeId);
                }
            }
            return nullptr;
        };
        const Node* modulation = source("modulation");
        const Node* unison = source("unison");
        const Node* pitch = source("pitch");
        const Node* scratch = source("scratch");
        REQUIRE(modulation != nullptr);
        REQUIRE(unison != nullptr);
        REQUIRE(pitch != nullptr);
        REQUIRE(scratch != nullptr);
        REQUIRE(modulation->bounds.getBottom() + 24.f <= unison->bounds.getY() + 0.01f);
        REQUIRE(unison->bounds.getBottom() + 24.f <= pitch->bounds.getY() + 0.01f);
        REQUIRE(pitch->bounds.getBottom() + 24.f <= scratch->bounds.getY() + 0.01f);
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}
