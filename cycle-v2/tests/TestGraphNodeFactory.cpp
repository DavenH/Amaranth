#include <catch2/catch_test_macros.hpp>

#include <Audio/CycleDsp/EffectParameterMapping.h>

#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "UI/NodeCanvasScene.h"
#include "UI/NodePortGeometry.h"

using namespace CycleV2;

TEST_CASE("Graph node factory creates canonical envelope nodes", "[cycle-v2][graph]") {
    const Node node = GraphNodeFactory().createNode(NodeKind::Envelope, "env", { 10.f, 20.f });

    REQUIRE(node.id == "env");
    REQUIRE(node.kind == NodeKind::Envelope);
    REQUIRE(node.bounds.getX() == 10.f);
    REQUIRE(node.bounds.getY() == 20.f);
    REQUIRE(node.inputs.size() == 2);
    REQUIRE(node.inputs[0].id == "red");
    REQUIRE(node.inputs[1].id == "blue");
    REQUIRE(node.inputs[0].side == PortSide::Left);
    REQUIRE(node.inputs[1].side == PortSide::Left);
    REQUIRE(node.outputs.size() == 1);
    REQUIRE(node.outputs.front().domain == PortDomain::ControlSignal);
    REQUIRE(node.outputs.front().connectionKind == ConnectionKind::Signal);
    REQUIRE(parameterValueForNode(node, "purpose") == "control");
    REQUIRE(node.bounds.getWidth() == 295.2f);
    REQUIRE(node.model != nullptr);
    REQUIRE(node.model->schemaId() == "envelope");
    REQUIRE(node.model->revision() == 1);
    REQUIRE(parameterValueForNode(node, "dynamic").isEmpty());
}

TEST_CASE("Voice Context exposes typed voice configuration inputs", "[cycle-v2][graph][voice-context]") {
    const Node voice = GraphNodeFactory().createNode(NodeKind::VoiceContext, "voice", {});

    REQUIRE(voice.inputs.size() == 4);
    REQUIRE(voice.inputs[0].id == "modulation");
    REQUIRE(voice.inputs[0].connectionKind == ConnectionKind::ConfigurationAttachment);
    REQUIRE(voice.inputs[0].attachmentType == AttachmentType::ModulationTriple);
    REQUIRE(voice.inputs[0].side == PortSide::Left);
    REQUIRE(voice.inputs[1].id == "unison");
    REQUIRE(voice.inputs[1].connectionKind == ConnectionKind::ConfigurationAttachment);
    REQUIRE(voice.inputs[1].attachmentType == AttachmentType::Unison);
    REQUIRE(voice.inputs[1].side == PortSide::Left);
    REQUIRE(voice.inputs[2].id == "pitch");
    REQUIRE(voice.inputs[2].domain == PortDomain::PitchSignal);
    REQUIRE(voice.inputs[2].side == PortSide::Left);
    REQUIRE(voice.inputs[3].id == "scratch");
    REQUIRE(voice.inputs[3].purpose == PortPurpose::ScratchAttachment);
    REQUIRE(voice.inputs[3].connectionKind == ConnectionKind::ProcessingAttachment);
    REQUIRE(voice.inputs[3].attachmentType == AttachmentType::ScratchEnvelope);
    REQUIRE(parameterValueForNode(voice, "voiceLength")
            == String(CycleDsp::voiceLengthUnitValue(1.0f)));
    REQUIRE(parameterValueForNode(voice, "controlInterval") == "64");
    REQUIRE(parameterValueForNode(voice, "pitchIndependentSpectralControl") == "1");
    REQUIRE(parameterValueForNode(voice, "frameInterpolation") == "cubicBSpline");
    REQUIRE(voice.bounds.getWidth() == 280.f);
    REQUIRE(voice.bounds.getHeight() == 182.f);

    const float socketRadius = NodePortGeometry::socketDiameter * 0.5f;
    for (const auto& input : voice.inputs) {
        REQUIRE(input.side == PortSide::Left);
        const Point<float> centre = NodeCanvasScene::portWorldCentre(voice, input);
        REQUIRE(centre.y - socketRadius >= voice.bounds.getY());
        REQUIRE(centre.y + socketRadius <= voice.bounds.getBottom());
    }
}

TEST_CASE("Voice Context normalization preserves its readable preview width",
        "[cycle-v2][graph][voice-context]") {
    Node voice = GraphNodeFactory().createNode(NodeKind::VoiceContext, "voice", {});
    voice.bounds.setWidth(250.f);

    NodeDefinitionRegistry::instance().normalize(voice);

    REQUIRE(voice.bounds.getWidth() == 280.f);
}

TEST_CASE("Envelope purpose changes output semantics and removes incompatible edges",
        "[cycle-v2][graph][envelope]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Envelope, "envelope", {}));
    graph.addNode(factory.createNode(NodeKind::Multiply, "multiply", {}));
    REQUIRE(GraphEditor().connect(
            graph,
            { "envelope", "env", false },
            { "multiply", "right", true }).succeeded());

    const auto changed = GraphNodeStateEditor().setNodeParameter(
            graph, "envelope", "purpose", "Purpose", "pitch");

    REQUIRE(changed.succeeded());
    REQUIRE(changed.changes.topologyChanged);
    REQUIRE(changed.changes.removedEdges.size() == 1);
    REQUIRE(graph.getEdges().empty());
    const Node* envelope = graph.findNode("envelope");
    REQUIRE(envelope != nullptr);
    REQUIRE(envelope->outputs.front().domain == PortDomain::PitchSignal);
    REQUIRE(envelope->outputs.front().label == "Pitch");
}

TEST_CASE("Canonical normalization adds node-based morph inputs to saved nodes",
        "[cycle-v2][graph][morph]") {
    Node envelope;
    envelope.kind = NodeKind::Envelope;
    envelope.id = "saved-envelope";
    envelope.parameters.push_back({ "dynamic", "Dynamic While Live", "1" });
    Node mesh;
    mesh.kind = NodeKind::TrilinearMesh;
    mesh.id = "saved-mesh";
    mesh.inputs = {
            { "context", "Context", PortDomain::DomainContext },
            { "scratch", "Scratch", PortDomain::ControlSignal,
                    ChannelLayout::Mono, PortPurpose::ScratchAttachment }
    };

    NodeDefinitionRegistry::instance().normalize(envelope);
    NodeDefinitionRegistry::instance().normalize(mesh);

    REQUIRE(envelope.inputs.size() == 2);
    REQUIRE(envelope.inputs[0].id == "red");
    REQUIRE(envelope.inputs[1].id == "blue");
    REQUIRE(parameterValueForNode(envelope, "dynamic").isEmpty());
    REQUIRE(mesh.inputs.size() == 5);
    REQUIRE(mesh.inputs[2].id == "yellow");
    REQUIRE(mesh.inputs[3].id == "red");
    REQUIRE(mesh.inputs[4].id == "blue");
    REQUIRE(parameterValueForNode(mesh, "link.yellow") == "1");
    REQUIRE(parameterValueForNode(mesh, "link.red") == "1");
    REQUIRE(parameterValueForNode(mesh, "link.blue") == "1");
}

TEST_CASE("Graph node factory creates canonical FFT nodes", "[cycle-v2][graph]") {
    const Node node = GraphNodeFactory().createNode(NodeKind::Fft, "fft", { 0.f, 0.f });

    REQUIRE(labelForNodeKind(node.kind) == String::fromUTF8("Time → Freq"));
    REQUIRE(node.inputs.size() == 1);
    REQUIRE(node.inputs.front().domain == PortDomain::TimeSignal);
    REQUIRE(node.inputs.front().channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(node.outputs.size() == 2);
    REQUIRE(node.outputs[0].domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(node.outputs[1].domain == PortDomain::SpectralPhaseSignal);
    REQUIRE(parameterValueForNode(node, "cycleFrames") == "2048");
    REQUIRE(parameterValueForNode(node, "mode") == "cycle");
    REQUIRE(parameterValueForNode(node, "window").isEmpty());

    const Node inverse = GraphNodeFactory().createNode(NodeKind::Ifft, "ifft", { 0.f, 0.f });
    REQUIRE(labelForNodeKind(inverse.kind) == String::fromUTF8("Freq → Time"));
    REQUIRE(parameterValueForNode(inverse, "mode") == "cyclic");
}

TEST_CASE("Graph node factory creates mesh and arithmetic nodes", "[cycle-v2][graph]") {
    const Node mesh = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    const Node add = GraphNodeFactory().createNode(NodeKind::Add, "add", {});

    REQUIRE(labelForNodeKind(mesh.kind) == "Trilinear Mesh");
    REQUIRE(mesh.outputs.size() == 1);
    REQUIRE(mesh.inputs.size() == 5);
    REQUIRE(mesh.inputs[0].domain == PortDomain::DomainContext);
    REQUIRE(mesh.inputs[1].id == "scratch");
    REQUIRE(mesh.inputs[1].purpose == PortPurpose::ScratchAttachment);
    REQUIRE(mesh.inputs[2].id == "yellow");
    REQUIRE(mesh.inputs[3].id == "red");
    REQUIRE(mesh.inputs[4].id == "blue");
    REQUIRE(mesh.inputs[2].domain == PortDomain::ControlSignal);
    REQUIRE(mesh.inputs[2].side == PortSide::Left);
    REQUIRE(mesh.inputs[3].side == PortSide::Left);
    REQUIRE(mesh.inputs[4].side == PortSide::Left);
    REQUIRE(mesh.bounds.getHeight() == 215.f);
    REQUIRE(mesh.inputs[0].side == PortSide::Bottom);
    REQUIRE(parameterValueForNode(mesh, "link.yellow") == "1");
    REQUIRE(parameterValueForNode(mesh, "link.red") == "1");
    REQUIRE(parameterValueForNode(mesh, "link.blue") == "1");

    REQUIRE(mesh.outputs.front().domain == PortDomain::ControlSignal);

    REQUIRE(labelForNodeKind(add.kind) == "Add");
    REQUIRE(add.inputs.size() == 2);
    REQUIRE(add.outputs.size() == 1);
    REQUIRE(add.inputs[1].side == PortSide::Left);
    REQUIRE(add.outputs.front().domain == PortDomain::ControlSignal);
    REQUIRE(add.bounds.getWidth() == 150.f);
    REQUIRE(add.bounds.getHeight() == 118.f);

    const Node multiply = GraphNodeFactory().createNode(NodeKind::Multiply, "mul", {});
    REQUIRE(multiply.inputs[0].domain == PortDomain::ControlSignal);
    REQUIRE(multiply.inputs[1].side == PortSide::Left);
    REQUIRE(multiply.outputs.front().domain == PortDomain::ControlSignal);
    REQUIRE(multiply.bounds.getWidth() == add.bounds.getWidth());
    REQUIRE(multiply.bounds.getHeight() == add.bounds.getHeight());

}

TEST_CASE("Graph node factory creates menu node families", "[cycle-v2][graph]") {
    const Node voice = GraphNodeFactory().createNode(NodeKind::VoiceContext, "voice", {});
    const Node wave = GraphNodeFactory().createNode(NodeKind::WaveSource, "wave", {});
    const Node image = GraphNodeFactory().createNode(NodeKind::ImageSource, "image", {});
    const Node ir = GraphNodeFactory().createNode(NodeKind::ImpulseResponse, "ir", {});

    REQUIRE(voice.outputs.front().domain == PortDomain::DomainContext);
    REQUIRE(parameterValueForNode(voice, "domain").isEmpty());
    REQUIRE(parameterValueForNode(voice, "octave") == "0");
    REQUIRE(parameterValueForNode(voice, "pitch") == "0");
    REQUIRE(parameterValueForNode(voice, "portamento") == "0");
    REQUIRE(parameterValueForNode(voice, "oversampling") == "1x");
    REQUIRE(wave.inputs.front().domain == PortDomain::DomainContext);
    REQUIRE(wave.outputs.front().domain == PortDomain::TimeSignal);
    REQUIRE(image.inputs.front().domain == PortDomain::DomainContext);
    REQUIRE(ir.inputs.front().domain == PortDomain::TimeSignal);
    REQUIRE(ir.outputs.front().domain == PortDomain::TimeSignal);
}

TEST_CASE("Graph editor adds nodes with unique ids", "[cycle-v2][graph]") {
    NodeGraph graph = NodeGraph::createDemoGraph();

    const auto result = GraphEditor().addNode(graph, NodeKind::Envelope, { 100.f, 100.f });

    REQUIRE(result.succeeded());
    REQUIRE(result.nodeId == "env2");
    REQUIRE(graph.getNodes().back().id == "env2");
    REQUIRE(graph.getNodes().back().kind == NodeKind::Envelope);
}

TEST_CASE("Graph node factory creates stereo split and join nodes", "[cycle-v2][graph]") {
    const Node split = GraphNodeFactory().createNode(NodeKind::StereoSplit, "split", {});
    const Node join = GraphNodeFactory().createNode(NodeKind::StereoJoin, "join", {});

    REQUIRE(split.inputs.size() == 1);
    REQUIRE(split.inputs.front().channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(split.outputs.size() == 2);
    REQUIRE(split.outputs[0].channelLayout == ChannelLayout::Left);
    REQUIRE(split.outputs[1].channelLayout == ChannelLayout::Right);

    REQUIRE(join.inputs.size() == 2);
    REQUIRE(join.inputs[0].channelLayout == ChannelLayout::Left);
    REQUIRE(join.inputs[1].channelLayout == ChannelLayout::Right);
    REQUIRE(join.outputs.front().channelLayout == ChannelLayout::LinkedStereo);
}

TEST_CASE("Graph node factory sizes nodes from their content", "[cycle-v2][graph]") {
    const Node mesh = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    const Node env = GraphNodeFactory().createNode(NodeKind::Envelope, "env", {});
    REQUIRE(mesh.bounds.getWidth() >= 280.f);
    REQUIRE(mesh.bounds.getHeight() >= 200.f);
    REQUIRE(env.bounds.getWidth() >= 240.f);
    REQUIRE(env.bounds.getHeight() >= 160.f);
    REQUIRE(env.bounds.getHeight() <= 225.f);
}
