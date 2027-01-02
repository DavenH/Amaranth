#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "NodeGraphTestAccess.h"

#include "Graph/GraphCompiler.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Nodes/Control/ModulationTriple.h"
#include "Graph/GraphNodeFactory.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"

#include <algorithm>

using namespace CycleV2;

namespace {

Port input(String id, PortDomain domain) {
    return { id, id, domain, ChannelLayout::Mono, PortPurpose::Signal, true };
}

Port output(String id, PortDomain domain) {
    return { id, id, domain, ChannelLayout::Mono, PortPurpose::Signal, false };
}

Node graphNode(String id, std::vector<Port> inputs, std::vector<Port> outputs) {
    return {
        id,
        NodeKind::GenericProcessor,
        {},
        {},
        {},
        std::move(inputs),
        std::move(outputs)
    };
}

int orderIndex(const GraphExecutionPlan& plan, const String& nodeId) {
    const auto found = std::find(plan.nodeOrder.begin(), plan.nodeOrder.end(), nodeId);
    REQUIRE(found != plan.nodeOrder.end());
    return static_cast<int>(std::distance(plan.nodeOrder.begin(), found));
}

const Edge& findSignalEdge(const GraphExecutionPlan& plan, const String& sourceNodeId, const String& destNodeId) {
    const auto found = std::find_if(
            plan.signalEdges.begin(),
            plan.signalEdges.end(),
            [&](const Edge& edge) {
                return edge.sourceNodeId == sourceNodeId && edge.destNodeId == destNodeId;
            });

    REQUIRE(found != plan.signalEdges.end());
    return *found;
}

const GraphExecutionStep& findStep(const GraphExecutionPlan& plan, const String& nodeId) {
    const auto found = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [&](const GraphExecutionStep& step) {
                return step.nodeId == nodeId;
            });

    REQUIRE(found != plan.steps.end());
    return *found;
}

int stepPlanIndex(const GraphExecutionPlan& plan, const String& nodeId) {
    const auto found = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [&](const GraphExecutionStep& step) {
                return step.nodeId == nodeId;
            });
    REQUIRE(found != plan.steps.end());
    return static_cast<int>(std::distance(plan.steps.begin(), found));
}

const GraphBufferPlan& findBuffer(const GraphExecutionPlan& plan, const String& sourceNodeId, const String& sourcePortId) {
    const auto found = std::find_if(
            plan.buffers.begin(),
            plan.buffers.end(),
            [&](const GraphBufferPlan& buffer) {
                return buffer.sourceNodeId == sourceNodeId && buffer.sourcePortId == sourcePortId;
            });

    REQUIRE(found != plan.buffers.end());
    return *found;
}

void setParameter(Node& node, const String& id, const String& value) {
    const auto found = std::find_if(
            node.parameters.begin(),
            node.parameters.end(),
            [&](const NodeParameter& parameter) {
                return parameter.id == id;
            });
    REQUIRE(found != node.parameters.end());
    found->value = value;
}

}

TEST_CASE("Demo graph compiles to a stable execution order", "[cycle-v2][graph]") {
    const auto result = GraphCompiler().compile(NodeGraph::createDemoGraph());

    REQUIRE(result.succeeded());
    REQUIRE(result.plan.attachments.size() == 2);
    REQUIRE(result.plan.signalEdges.size() == 15);
    REQUIRE(result.plan.buffers.size() == 16);
    REQUIRE(result.plan.steps.size() == result.plan.nodeOrder.size());
    REQUIRE(result.plan.voiceContexts.size() == 1);

    const auto& plan = result.plan;
    REQUIRE(orderIndex(plan, "voice") < orderIndex(plan, "waveMesh"));
    REQUIRE(orderIndex(plan, "scratchEnv") < orderIndex(plan, "waveMesh"));
    REQUIRE(orderIndex(plan, "waveMesh") < orderIndex(plan, "fft"));
    REQUIRE(orderIndex(plan, "scratchEnv") < orderIndex(plan, "magMesh"));
    REQUIRE(orderIndex(plan, "fft") < orderIndex(plan, "addMag"));
    REQUIRE(orderIndex(plan, "magMesh") < orderIndex(plan, "addMag"));
    REQUIRE(orderIndex(plan, "fft") < orderIndex(plan, "addPhase"));
    REQUIRE(orderIndex(plan, "phaseMesh") < orderIndex(plan, "addPhase"));
    REQUIRE(orderIndex(plan, "addMag") < orderIndex(plan, "ifft"));
    REQUIRE(orderIndex(plan, "addPhase") < orderIndex(plan, "ifft"));
    REQUIRE(orderIndex(plan, "ifft") < orderIndex(plan, "multiply"));
    REQUIRE(orderIndex(plan, "env") < orderIndex(plan, "multiply"));
    REQUIRE(orderIndex(plan, "multiply") < orderIndex(plan, "voiceOutput"));
    REQUIRE(orderIndex(plan, "voiceOutput") < orderIndex(plan, "globalInput"));
    REQUIRE(orderIndex(plan, "globalInput") < orderIndex(plan, "out"));

    REQUIRE(std::any_of(
            findStep(plan, "waveMesh").inputs.begin(),
            findStep(plan, "waveMesh").inputs.end(),
            [](const GraphStepInput& input) {
                return input.sourceNodeId == "voice"
                        && input.domain == PortDomain::DomainContext;
            }));
    REQUIRE(findStep(plan, "waveMesh").audioRole == AudioModuleRole::MeshSource);
    REQUIRE(findStep(plan, "waveMesh").previewRole == PreviewModuleRole::MeshSurface);
    REQUIRE(findStep(plan, "waveMesh").cycle1AdapterBacked);
    REQUIRE(findStep(plan, "waveMesh").cycle1Reference
            == "cycle/src/Curve/Rasterization/Rasterizer/VoiceMeshRasterizer.cpp");
    REQUIRE(findStep(plan, "fft").audioRole == AudioModuleRole::Fft);
    REQUIRE_FALSE(findStep(plan, "fft").previewable);
    REQUIRE(findStep(plan, "fft").cycleFrames == 2048);
    REQUIRE(findStep(plan, "fft").latencyCycles == 0);
    REQUIRE(findStep(plan, "fft").transformMode == "cycle");
    REQUIRE(findStep(plan, "ifft").cycleFrames == 2048);
    REQUIRE(findStep(plan, "ifft").latencyCycles == 0);
    REQUIRE(findStep(plan, "ifft").transformMode == "cyclic");
    REQUIRE(findStep(plan, "multiply").audioRole == AudioModuleRole::Multiply);
    REQUIRE(findStep(plan, "out").previewable);
    REQUIRE(findStep(plan, "out").previewRole == PreviewModuleRole::OutputMeters);
    REQUIRE(findStep(plan, "multiply").inputs.size() == 2);
    REQUIRE(findStep(plan, "multiply").inputs[0].destPortId == "left");
    REQUIRE(findStep(plan, "multiply").inputs[0].destPortIndex == 0);
    REQUIRE(findStep(plan, "multiply").inputs[0].domain == PortDomain::TimeSignal);
    REQUIRE(findStep(plan, "multiply").inputs[0].channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(findStep(plan, "multiply").inputs[1].destPortId == "right");
    REQUIRE(findStep(plan, "multiply").inputs[1].destPortIndex == 1);
    REQUIRE(findStep(plan, "multiply").inputs[1].domain == PortDomain::EnvelopeSignal);
    REQUIRE(findSignalEdge(plan, "magMesh", "addMag").domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findSignalEdge(plan, "phaseMesh", "addPhase").domain == PortDomain::SpectralPhaseSignal);
    REQUIRE(findBuffer(plan, "magMesh", "out").domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findBuffer(plan, "phaseMesh", "out").domain == PortDomain::SpectralPhaseSignal);
    REQUIRE(findBuffer(plan, "ifft", "time").domain == PortDomain::TimeSignal);
    REQUIRE(findBuffer(plan, "ifft", "time").channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(plan.oscillatorRegions.size() == 1);
    const auto& region = plan.oscillatorRegions.front();
    REQUIRE(region.voiceContextNodeId == "voice");
    REQUIRE(region.strategy == OscillatorExecutionStrategy::SharedSpectralFrame);
    REQUIRE(region.reconstruction == SpectralReconstructionPolicy::CyclicFrameCrossfade);
    REQUIRE(region.laneCount == 1);
    REQUIRE(region.outputLatencySamples == 0);
    REQUIRE(region.tailPolicy == OscillatorTailPolicy::EnvelopeOwned);
    REQUIRE(region.outputTailSamples == 0);
    REQUIRE(region.materializationStepIndex == stepPlanIndex(plan, "ifft"));
    REQUIRE(findStep(plan, "waveMesh").executionCoordinate
            == ExecutionCoordinate::CycleField);
    REQUIRE(findStep(plan, "fft").executionCoordinate
            == ExecutionCoordinate::SpectralFrame);
    REQUIRE(findStep(plan, "magMesh").executionCoordinate
            == ExecutionCoordinate::SpectralFrame);
    REQUIRE(findStep(plan, "ifft").executionCoordinate
            == ExecutionCoordinate::SampleBlock);
    REQUIRE(findStep(plan, "multiply").executionCoordinate
            == ExecutionCoordinate::SampleBlock);
}

TEST_CASE("Compiler plans a time-only oscillator region per Unison lane",
        "[cycle-v2][graph][oscillator-region][unison]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::Unison, "unison", {}));
    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    graph.addNode(std::move(mesh));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "unison", "order", "Voices", "4").succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "unison", "unison", false },
            { "voice", "unison", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(result.plan.oscillatorRegions.size() == 1);
    const auto& region = result.plan.oscillatorRegions.front();
    REQUIRE(region.strategy == OscillatorExecutionStrategy::ChainedPerLane);
    REQUIRE(region.laneCount == 4);
    REQUIRE(region.outputLatencySamples == 0);
    REQUIRE(region.tailPolicy == OscillatorTailPolicy::EnvelopeOwned);
    REQUIRE(region.outputTailSamples == 0);
    REQUIRE(region.materializationStepIndex == stepPlanIndex(result.plan, "mesh"));
    REQUIRE(findStep(result.plan, "mesh").ownershipScope
            == RuntimeOwnershipScope::UnisonLane);
    REQUIRE(findStep(result.plan, "mesh").executionCoordinate
            == ExecutionCoordinate::CycleField);
}

TEST_CASE("Compiler rejects two active Voice Contexts before oscillator planning",
        "[cycle-v2][graph][oscillator-region]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "firstVoice", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "secondVoice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "firstMesh", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "secondMesh", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "merge", {}));
    graph.addEdge({
            "firstVoice", "context", "firstMesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "secondVoice", "context", "secondMesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "firstMesh", "out", "merge", "left",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "secondMesh", "out", "merge", "right",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE_FALSE(result.succeeded());
    REQUIRE(std::any_of(
            result.validationIssues.begin(),
            result.validationIssues.end(),
            [](const GraphValidationIssue& issue) {
                return issue.code == GraphValidationCode::MultipleActiveVoiceContexts;
            }));
}

TEST_CASE("Compiler materializes sibling spectral and chained oscillator regions before Add",
        "[cycle-v2][graph][oscillator-region][materialization]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "spectralMesh", {}));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "chainedMesh", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "spectralMesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "spectralMesh", "out", false },
            { "fft", "time", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "mag", false },
            { "ifft", "mag", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "phase", false },
            { "ifft", "phase", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "chainedMesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "ifft", "time", false },
            { "add", "left", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "chainedMesh", "out", false },
            { "add", "right", true }).succeeded());

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(result.plan.oscillatorRegions.size() == 2);
    REQUIRE(result.plan.oscillatorRegions[0].strategy
            == OscillatorExecutionStrategy::SharedSpectralFrame);
    REQUIRE(result.plan.oscillatorRegions[0].materializationStepIndex
            == stepPlanIndex(result.plan, "ifft"));
    REQUIRE(result.plan.oscillatorRegions[1].strategy
            == OscillatorExecutionStrategy::ChainedPerLane);
    REQUIRE(result.plan.oscillatorRegions[1].materializationStepIndex
            == stepPlanIndex(result.plan, "chainedMesh"));
    REQUIRE(findStep(result.plan, "add").oscillatorRegionIndex == -1);
    REQUIRE(findStep(result.plan, "add").executionCoordinate
            == ExecutionCoordinate::SampleBlock);
}

TEST_CASE("Compiler rejects unimplemented acyclic spectral reconstruction",
        "[cycle-v2][graph][oscillator-region][reconstruction]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    Node ifft = factory.createNode(NodeKind::Ifft, "ifft", {});
    const auto mode = std::find_if(
            ifft.parameters.begin(),
            ifft.parameters.end(),
            [](const NodeParameter& parameter) {
                return parameter.id == "mode";
            });
    REQUIRE(mode != ifft.parameters.end());
    mode->value = "acyclicCarry";
    graph.addNode(std::move(ifft));
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "mesh", "out", false },
            { "fft", "time", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "mag", false },
            { "ifft", "mag", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "phase", false },
            { "ifft", "phase", true }).succeeded());

    const auto result = GraphCompiler().compile(graph);

    REQUIRE_FALSE(result.succeeded());
    REQUIRE(result.compileIssues.size() == 1);
    REQUIRE(result.compileIssues.front().code
            == GraphCompileCode::UnsupportedReconstructionPolicy);
    REQUIRE(result.compileIssues.front().message.contains("acyclicCarry"));
}

TEST_CASE("Compiler does not require reconstruction policy for spectral analysis",
        "[cycle-v2][graph][oscillator-region][analysis]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "mesh", "out", false },
            { "fft", "time", true }).succeeded());

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(result.plan.oscillatorRegions.size() == 1);
    REQUIRE(result.plan.oscillatorRegions.front().strategy
            == OscillatorExecutionStrategy::SharedSpectralFrame);
    REQUIRE(result.plan.oscillatorRegions.front().materializationStepIndex
            == stepPlanIndex(result.plan, "fft"));
    REQUIRE(findStep(result.plan, "fft").executionTrait
            == NodeExecutionTrait::SpectralTransform);
}

TEST_CASE("Voice Context defaults resolve per axis with explicit override precedence",
        "[cycle-v2][graph][voice-context][modulation]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "octave", "Octave", "1").succeeded());
    Node triple = factory.createNode(NodeKind::ModulationTriple, "triple", {});
    for (auto& parameter : triple.parameters) {
        if (parameter.id == "yellowSource" || parameter.id == "blueSource") {
            parameter.value = "constant";
        } else if (parameter.id == "yellowConstant") {
            parameter.value = "0.2";
        } else if (parameter.id == "blueConstant") {
            parameter.value = "0.8";
        }
    }
    graph.addNode(std::move(triple));
    graph.addNode(factory.createNode(NodeKind::ModulationSource, "explicitRed", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "dimensionCount", "Dimensions", "3").succeeded());
    REQUIRE(GraphEditor().connect(
            graph, { "triple", "modulation", false }, { "voice", "modulation", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph, { "voice", "context", false }, { "mesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph, { "explicitRed", "value", false }, { "mesh", "red", true }).succeeded());

    const auto compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    const auto& mesh = findStep(compiled.plan, "mesh");
    REQUIRE(std::count_if(mesh.inputs.begin(), mesh.inputs.end(), [](const auto& input) {
        return input.sourcePortId.startsWith("default.");
    }) == 2);
    REQUIRE(std::any_of(mesh.inputs.begin(), mesh.inputs.end(), [](const auto& input) {
        return input.destPortId == "red" && input.sourceNodeId == "explicitRed";
    }));
    const auto implicit = std::find_if(
            compiled.plan.buffers.begin(),
            compiled.plan.buffers.end(),
            [](const auto& buffer) {
                return buffer.defaultModulationSlot == DefaultModulationSlot::Yellow;
            });
    REQUIRE(implicit != compiled.plan.buffers.end());
    const auto configuration = std::dynamic_pointer_cast<const ModulationTripleConfiguration>(
            implicit->defaultModulation);
    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->sources[0].constant == Catch::Approx(0.2f));
    REQUIRE(implicit->defaultModulationNoteOffset == 12);
}

TEST_CASE("Voice Context compiles its synthesis control interval",
        "[cycle-v2][graph][voice-context][control-rate]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "voice",
            "controlInterval",
            "Control Interval",
            "256").succeeded());

    const auto compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.size() == 1);
    REQUIRE(compiled.plan.voiceContexts.front().controlIntervalSamples == 256);
}

TEST_CASE("Voice Context compiles pitch-independent spectral control",
        "[cycle-v2][graph][voice-context][control-rate]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.size() == 1);
    const auto& context = compiled.plan.voiceContexts.front();
    REQUIRE(context.pitchIndependentSpectralControl);
    REQUIRE(context.controlIntervalSamples == 64);
    REQUIRE(context.frameInterpolation == CycleDsp::FrameInterpolation::CubicBSpline);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "pitchIndependentSpectralControl", "Pitch-independent spectral control",
            "0").succeeded());
    const auto legacy = GraphCompiler().compile(graph);
    REQUIRE(legacy.succeeded());
    REQUIRE_FALSE(legacy.plan.voiceContexts.front().pitchIndependentSpectralControl);
}

TEST_CASE("Voice Context defaults reach volume and scratch Envelope sidechains",
        "[cycle-v2][graph][voice-context][modulation][envelope]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::ModulationTriple, "triple", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    Node volume = factory.createNode(NodeKind::Envelope, "volume", {});
    for (auto& parameter : volume.parameters) {
        if (parameter.id == "purpose") {
            parameter.value = "volume";
        }
    }
    NodeDefinitionRegistry::instance().normalize(volume);
    graph.addNode(std::move(volume));
    Node scratch = factory.createNode(NodeKind::Envelope, "scratch", {});
    for (auto& parameter : scratch.parameters) {
        if (parameter.id == "purpose") {
            parameter.value = "scratch";
        }
    }
    NodeDefinitionRegistry::instance().normalize(scratch);
    graph.addNode(std::move(scratch));
    graph.addNode(factory.createNode(NodeKind::Multiply, "multiply", {}));

    GraphEditor editor;
    REQUIRE(editor.connect(
            graph,
            { "triple", "modulation", false },
            { "voice", "modulation", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "mesh", "out", false },
            { "multiply", "left", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "volume", "env", false },
            { "multiply", "right", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "scratch", "env", false },
            { "mesh", "scratch", true }).succeeded());

    for (const String id : { "mesh", "volume", "scratch" }) {
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph, id, "dimensionCount", "Dimensions", id == "mesh" ? "3" : "2").succeeded());
    }
    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    const auto defaultInputCount = [](const GraphExecutionStep& step) {
        return std::count_if(step.inputs.begin(), step.inputs.end(), [](const auto& input) {
            return input.sourcePortId.startsWith("default.");
        });
    };
    REQUIRE(defaultInputCount(findStep(compiled.plan, "mesh")) == 3);
    REQUIRE(defaultInputCount(findStep(compiled.plan, "volume")) == 2);
    REQUIRE(defaultInputCount(findStep(compiled.plan, "scratch")) == 2);
}

TEST_CASE("Voice Context default scratch lowers to each context Trimesh",
        "[cycle-v2][graph][voice-context][scratch]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    Node scratch = factory.createNode(NodeKind::Envelope, "scratch", {});
    for (auto& parameter : scratch.parameters) {
        if (parameter.id == "purpose") {
            parameter.value = "scratch";
        } else if (parameter.id == "enabled") {
            parameter.value = "0";
        }
    }
    NodeDefinitionRegistry::instance().normalize(scratch);
    graph.addNode(std::move(scratch));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "first", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "second", {}));

    GraphEditor editor;
    REQUIRE(editor.connect(
            graph,
            { "scratch", "env", false },
            { "voice", "scratch", true }).succeeded());
    for (const String& target : { "first", "second" }) {
        REQUIRE(editor.connect(
                graph,
                { "voice", "context", false },
                { target, "context", true }).succeeded());
    }

    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.size() == 1);
    REQUIRE(compiled.plan.voiceContexts.front().defaultScratchNodeId == "scratch");
    for (const String& target : { "first", "second" }) {
        const GraphExecutionStep& step = findStep(compiled.plan, target);
        REQUIRE(step.attachments.size() == 1);
        REQUIRE(step.attachments.front().sourceNodeId == "scratch");
        REQUIRE(step.attachments.front().destPortId == "scratch");
        const auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
                step.configuration.value);
        REQUIRE(configuration != nullptr);
        REQUIRE_FALSE(configuration->scratchSourceEnabled);
    }
    REQUIRE(std::count_if(
            compiled.plan.attachments.begin(),
            compiled.plan.attachments.end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "scratch"
                        && edge.destPortId == "scratch";
            }) == 3);
}

TEST_CASE("Voice Context scratch reaches Trimesh branches in its oscillator region",
        "[cycle-v2][graph][voice-context][scratch][oscillator-region]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    graph.removeEdgesFromOutput("scratchEnv", "env");
    Node* voice = NodeGraphTestAccess::findNodeForEditing(graph, "voice");
    REQUIRE(voice != nullptr);
    NodeDefinitionRegistry::instance().normalize(*voice);
    graph.addEdge({
            "scratchEnv",
            "env",
            "voice",
            "scratch",
            PortDomain::EnvelopeSignal,
            ConnectionKind::ProcessingAttachment,
            AttachmentType::ScratchEnvelope
    });

    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    for (const String& target : { "waveMesh", "magMesh", "phaseMesh" }) {
        INFO("Missing inherited scratch binding for " << target);
        REQUIRE(effectiveScratchSourceNodeId(findStep(compiled.plan, target))
                == "scratchEnv");
    }
}

TEST_CASE("Inactive extra Voice Context does not replace the active scratch default",
        "[cycle-v2][graph][voice-context][scratch]") {
    GraphNodeFactory factory;
    GraphEditor editor;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voiceA", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voiceB", {}));
    graph.addNode(factory.createNode(NodeKind::Envelope, "scratchA", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "meshA", {}));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "scratchA",
            "purpose",
            "Purpose",
            "scratch").succeeded());
    REQUIRE(editor.connect(
            graph,
            { "voiceA", "context", false },
            { "meshA", "context", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "scratchA", "env", false },
            { "voiceA", "scratch", true }).succeeded());

    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    REQUIRE(effectiveScratchSourceNodeId(findStep(compiled.plan, "meshA")) == "scratchA");
}

TEST_CASE("Direct Trimesh scratch overrides the Voice Context default",
        "[cycle-v2][graph][voice-context][scratch]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    for (const String& id : { "defaultScratch", "localScratch" }) {
        Node scratch = factory.createNode(NodeKind::Envelope, id, {});
        for (auto& parameter : scratch.parameters) {
            if (parameter.id == "purpose") {
                parameter.value = "scratch";
            } else if (parameter.id == "enabled" && id == "defaultScratch") {
                parameter.value = "0";
            }
        }
        NodeDefinitionRegistry::instance().normalize(scratch);
        graph.addNode(std::move(scratch));
    }
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));

    GraphEditor editor;
    REQUIRE(editor.connect(
            graph,
            { "defaultScratch", "env", false },
            { "voice", "scratch", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());
    REQUIRE(editor.connect(
            graph,
            { "localScratch", "env", false },
            { "mesh", "scratch", true }).succeeded());

    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    const GraphExecutionStep& mesh = findStep(compiled.plan, "mesh");
    REQUIRE(mesh.attachments.size() == 1);
    REQUIRE(mesh.attachments.front().sourceNodeId == "localScratch");
    const auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
            mesh.configuration.value);
    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->scratchSourceEnabled);
}

TEST_CASE("Use Voice Time suppresses inherited scratch without runtime work",
        "[cycle-v2][graph][voice-context][scratch]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    Node scratch = factory.createNode(NodeKind::Envelope, "scratch", {});
    for (auto& parameter : scratch.parameters) {
        if (parameter.id == "purpose") {
            parameter.value = "scratch";
        }
    }
    NodeDefinitionRegistry::instance().normalize(scratch);
    graph.addNode(std::move(scratch));
    graph.addNode(factory.createNode(NodeKind::ScratchDefaultOverride, "voiceTime", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "inherits", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "excludedFirst", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "excludedSecond", {}));

    GraphEditor editor;
    REQUIRE(editor.connect(
            graph,
            { "scratch", "env", false },
            { "voice", "scratch", true }).succeeded());
    for (const String& target : { "inherits", "excludedFirst", "excludedSecond" }) {
        REQUIRE(editor.connect(
                graph,
                { "voice", "context", false },
                { target, "context", true }).succeeded());
    }
    for (const String& target : { "excludedFirst", "excludedSecond" }) {
        REQUIRE(editor.connect(
                graph,
                { "voiceTime", "scratch", false },
                { target, "scratch", true }).succeeded());
    }

    const GraphCompileResult compiled = GraphCompiler().compile(graph);

    REQUIRE(compiled.succeeded());
    REQUIRE(findStep(compiled.plan, "inherits").attachments.size() == 1);
    REQUIRE(findStep(compiled.plan, "inherits").attachments.front().sourceNodeId == "scratch");
    REQUIRE(findStep(compiled.plan, "excludedFirst").attachments.empty());
    REQUIRE(findStep(compiled.plan, "excludedSecond").attachments.empty());
    REQUIRE(std::none_of(
            compiled.plan.steps.begin(),
            compiled.plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.kind == NodeKind::ScratchDefaultOverride;
            }));
    REQUIRE(std::none_of(
            compiled.plan.buffers.begin(),
            compiled.plan.buffers.end(),
            [](const GraphBufferPlan& buffer) {
                return buffer.sourceNodeId == "voiceTime";
            }));
    REQUIRE(std::none_of(
            compiled.plan.attachments.begin(),
            compiled.plan.attachments.end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "voiceTime";
            }));
}

TEST_CASE("Compiler indexes both dependency directions and probe addresses",
        "[cycle-v2][graph][runtime]") {
    NodeGraph graph;
    graph.addNode(graphNode(
            "source", {}, { output("signal", PortDomain::TimeSignal) }));
    graph.addNode(graphNode(
            "sink", { input("in", PortDomain::TimeSignal) }, {}));
    graph.addEdge({
            "source", "signal", "sink", "in", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addSignalProbe({ "probe", "source", "signal", "sink", "in", "Probe" });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    const auto& index = result.plan.dependencyIndex;
    REQUIRE(index.nodeIndexById.at("source") == 0);
    REQUIRE(index.nodeIndexById.at("sink") == 1);
    REQUIRE((index.dependents == std::vector<std::vector<int>> { { 1 }, {} }));
    REQUIRE((index.dependencies == std::vector<std::vector<int>> { {}, { 0 } }));
    REQUIRE(result.plan.signalProbes.size() == 1);
    CHECK(result.plan.signalProbes.front().probeId == "probe");
    CHECK(result.plan.signalProbes.front().sourceStepIndex == 0);
    CHECK(result.plan.signalProbes.front().sourceOutputIndex == 0);
}

TEST_CASE("Probe step addresses ignore non-executable topology nodes",
        "[cycle-v2][graph][runtime][probe]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Unison, "unison", {}));
    graph.addNode(graphNode(
            "source", {}, { output("signal", PortDomain::TimeSignal) }));
    graph.addSignalProbe({ "probe", "source", "signal", {}, {}, "Probe" });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(result.plan.nodeOrder.size() == 2);
    REQUIRE(result.plan.steps.size() == 1);
    CHECK(result.plan.dependencyIndex.nodeIndexById.at("source") == 1);
    CHECK(result.plan.dependencyIndex.stepIndexById.at("source") == 0);
    REQUIRE(result.plan.signalProbes.size() == 1);
    CHECK(result.plan.signalProbes.front().sourceStepIndex == 0);
    CHECK(result.plan.signalProbes.front().sourceOutputIndex == 0);
}

TEST_CASE("Compiler publishes stable waveshaper DSP configurations", "[cycle-v2][graph][configuration]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Waveshaper, "shape", { 0.f, 0.f }));
    GraphCompiler compiler;

    const auto first = compiler.compile(graph);
    const auto unchanged = compiler.compile(graph);
    REQUIRE(GraphNodeStateEditor().setNodeParameter(graph, "shape", "pre", "Pre", "0.75").succeeded());
    const auto changed = compiler.compile(graph);

    REQUIRE(first.succeeded());
    REQUIRE(first.plan.steps.front().configuration.isValid());
    REQUIRE(unchanged.plan.steps.front().configuration.revision
            == first.plan.steps.front().configuration.revision);
    REQUIRE(unchanged.plan.steps.front().configuration.value
            == first.plan.steps.front().configuration.value);
    REQUIRE(changed.plan.steps.front().configuration.revision
            == first.plan.steps.front().configuration.revision + 1);
    REQUIRE(changed.plan.steps.front().configuration.value
            != first.plan.steps.front().configuration.value);
}

TEST_CASE("Compiler declares IFFT carry-buffer latency", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", { 0.f, 0.f }));
    graph.replaceNodeParameters("ifft", {
            { "cycleFrames", "Cycle Frames", "4096" },
            { "mode", "Mode", "acyclicCarry" }
    });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findStep(result.plan, "ifft").cycleFrames == 4096);
    REQUIRE(findStep(result.plan, "ifft").latencyCycles == 1);
    REQUIRE(findStep(result.plan, "ifft").transformMode == "acyclicCarry");
}

TEST_CASE("Compiler preserves FFT fixed-window mode", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::Fft, "fft", { 0.f, 0.f }));
    graph.replaceNodeParameters("fft", {
            { "cycleFrames", "Cycle Frames", "4096" },
            { "mode", "Mode", "fixedWindow" }
    });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findStep(result.plan, "fft").cycleFrames == 4096);
    REQUIRE(findStep(result.plan, "fft").latencyCycles == 0);
    REQUIRE(findStep(result.plan, "fft").transformMode == "fixedWindow");
}

TEST_CASE("Invalid graphs do not compile", "[cycle-v2][graph]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    graph.addEdge({ "voice", "context", "multiply", "audio", PortDomain::DomainContext, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE_FALSE(result.succeeded());
    REQUIRE_FALSE(result.validationIssues.empty());
    REQUIRE(result.compileIssues.empty());
    REQUIRE(result.plan.nodeOrder.empty());
}

TEST_CASE("Compiler resolves source domains from Trimesh parameters", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", { 240.f, 0.f });
    setParameter(mesh, "signalType", "spectralMagnitude");

    graph.addNode(std::move(mesh));
    graph.addNode(factory.createNode(NodeKind::Add, "add", { 520.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::Add, "next", { 760.f, 0.f }));
    graph.addEdge({ "mesh", "out", "add", "left", PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addEdge({ "add", "out", "next", "left", PortDomain::ControlSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findSignalEdge(result.plan, "mesh", "add").domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findSignalEdge(result.plan, "add", "next").domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findStep(result.plan, "add").inputs.front().domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findBuffer(result.plan, "mesh", "out").domain == PortDomain::SpectralMagnitudeSignal);
}

TEST_CASE("Magnitude shaping follows the Trimesh across Add and Multiply branches",
        "[cycle-v2][graph][spectral][transfer]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    setParameter(mesh, "signalType", "spectralMagnitude");
    setParameter(mesh, "polarity", "bipolar");
    graph.addNode(std::move(mesh));
    graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
    graph.addNode(factory.createNode(NodeKind::Multiply, "multiply", {}));
    graph.addEdge({ "mesh", "out", "add", "left", PortDomain::ControlSignal });
    graph.addEdge({ "mesh", "out", "multiply", "left", PortDomain::ControlSignal });
    graph.addEdge({ "mesh", "out", "multiply", "right", PortDomain::ControlSignal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    const auto& addTransfer = findStep(result.plan, "add").inputs[0].magnitudeTransfer;
    const auto& multiplyTransfer
            = findStep(result.plan, "multiply").inputs[0].magnitudeTransfer;
    for (const auto* input : { &addTransfer, &multiplyTransfer }) {
        const auto transfer = resolveSpectralMagnitudeTransfer(result.plan, *input);
        REQUIRE(transfer.mode == SpectralMagnitudeTransferMode::Spectrum);
        REQUIRE(transfer.bipolar);
    }
    REQUIRE(addTransfer.sourceStepIndex == multiplyTransfer.sourceStepIndex);
    REQUIRE(addTransfer.sourceBufferIndex == multiplyTransfer.sourceBufferIndex);
}

TEST_CASE("One implicit Voice Context supports explicit magnitude and phase branches",
        "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    Node magnitude = factory.createNode(NodeKind::TrilinearMesh, "magnitude", {});
    Node phaseA = factory.createNode(NodeKind::TrilinearMesh, "phaseA", {});
    Node phaseB = factory.createNode(NodeKind::TrilinearMesh, "phaseB", {});
    setParameter(magnitude, "signalType", "spectralMagnitude");
    setParameter(phaseA, "signalType", "spectralPhase");
    setParameter(phaseB, "signalType", "spectralPhase");

    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(std::move(magnitude));
    graph.addNode(std::move(phaseA));
    graph.addNode(std::move(phaseB));
    graph.addNode(factory.createNode(NodeKind::Add, "phaseAdd", {}));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    graph.addEdge({ "magnitude", "out", "ifft", "mag", PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addEdge({ "phaseA", "out", "phaseAdd", "left", PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addEdge({ "phaseB", "out", "phaseAdd", "right", PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addEdge({ "phaseAdd", "out", "ifft", "phase", PortDomain::ControlSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findBuffer(result.plan, "magnitude", "out").domain
            == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findBuffer(result.plan, "phaseA", "out").domain
            == PortDomain::SpectralPhaseSignal);
    REQUIRE(findBuffer(result.plan, "phaseB", "out").domain
            == PortDomain::SpectralPhaseSignal);
    REQUIRE(findSignalEdge(result.plan, "phaseAdd", "ifft").domain
            == PortDomain::SpectralPhaseSignal);
}

TEST_CASE("Compiler keeps wave source fixed in the time domain", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 240.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::Add, "add", { 520.f, 0.f }));
    graph.addEdge({ "wave", "out", "add", "left", PortDomain::TimeSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findSignalEdge(result.plan, "wave", "add").domain == PortDomain::TimeSignal);
    REQUIRE(findStep(result.plan, "add").inputs[0].domain == PortDomain::TimeSignal);
    REQUIRE(findBuffer(result.plan, "wave", "out").domain == PortDomain::TimeSignal);
}

TEST_CASE("Compiler resolves mesh output domains from explicit signal type", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode({
            "mag",
            NodeKind::GenericProcessor,
            {},
            {},
            {},
            {},
            { { "out", "Out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo, PortPurpose::Signal, false } }
    });
    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", { 260.f, 0.f });
    setParameter(mesh, "signalType", "spectralMagnitude");
    graph.addNode(std::move(mesh));
    graph.addNode(factory.createNode(NodeKind::Add, "add", { 520.f, 0.f }));
    graph.addEdge({ "mag", "out", "add", "left", PortDomain::SpectralMagnitudeSignal, ConnectionKind::Signal });
    graph.addEdge({ "mesh", "out", "add", "right", PortDomain::ControlSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findSignalEdge(result.plan, "mesh", "add").domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(findBuffer(result.plan, "mesh", "out").domain == PortDomain::SpectralMagnitudeSignal);
}

TEST_CASE("Compiler rejects processing cycles", "[cycle-v2][graph]") {
    NodeGraph graph;
    graph.addNode(graphNode(
            "a",
            { input("in", PortDomain::TimeSignal) },
            { output("out", PortDomain::TimeSignal) }));
    graph.addNode(graphNode(
            "b",
            { input("in", PortDomain::TimeSignal) },
            { output("out", PortDomain::TimeSignal) }));
    graph.addEdge({ "a", "out", "b", "in", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({ "b", "out", "a", "in", PortDomain::TimeSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE_FALSE(result.succeeded());
    REQUIRE(result.validationIssues.empty());
    REQUIRE(result.compileIssues.size() == 1);
    REQUIRE(result.compileIssues.front().code == GraphCompileCode::CycleDetected);
    REQUIRE(result.plan.nodeOrder.empty());
}

TEST_CASE("Compiler assigns output slots and source lifetimes before processing", "[cycle-v2][graph]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::Add, "add", {}));
    graph.addEdge({ "wave", "out", "add", "left", PortDomain::TimeSignal, ConnectionKind::Signal });

    const auto result = GraphCompiler().compile(graph);
    REQUIRE(result.succeeded());

    const auto& wave = findStep(result.plan, "wave");
    const auto& add = findStep(result.plan, "add");
    REQUIRE(wave.outputs.front().bufferIndex >= 0);
    REQUIRE(add.inputs.front().sourceBufferIndex == wave.outputs.front().bufferIndex);
    REQUIRE(add.inputs.front().sourceStepIndex >= 0);
    REQUIRE(result.plan.steps[(size_t) add.inputs.front().sourceStepIndex].nodeId == "wave");
    REQUIRE(add.inputs.front().sourceOutputIndex == 0);
    const auto& buffer = result.plan.buffers[(size_t) wave.outputs.front().bufferIndex];
    REQUIRE(buffer.firstProducerStep >= 0);
    REQUIRE(buffer.lastConsumerStep > buffer.firstProducerStep);
}

TEST_CASE("Compiler derives neutral global processing from Global Input",
        "[cycle-v2][graph][audio-scope]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceOutput, "voiceOut", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalInput, "globalInput", {}));
    graph.addNode(factory.createNode(NodeKind::Delay, "delay", {}));
    graph.addNode(factory.createNode(
            NodeKind::GenericProcessor,
            "downstream",
            {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "wave", "out", "voiceOut", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({
            "globalInput", "time", "delay", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delay", "time", "downstream", "in",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "downstream", "out", "out", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findStep(result.plan, "wave").ownershipScope
            == RuntimeOwnershipScope::SynthVoice);
    REQUIRE(findStep(result.plan, "delay").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(findStep(result.plan, "downstream").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(findStep(result.plan, "out").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(result.plan.voiceMixBufferIndices.size() == 1);
    REQUIRE(result.plan.voiceMixBufferIndices.front()
            == findStep(result.plan, "wave").outputs.front().bufferIndex);
}

TEST_CASE("Compiler derives runtime ownership from the authored global graph",
        "[cycle-v2][graph][audio-scope]") {
    GraphNodeFactory factory;
    GraphEditor editor;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::GenericProcessor, "voiceTerminal", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceOutput, "voiceOut", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalInput, "boundary", {}));
    graph.addNode(factory.createNode(NodeKind::Waveshaper, "shaper", {}));
    graph.addNode(factory.createNode(NodeKind::Delay, "delay", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "voiceTerminal", "out", "voiceOut", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "shaper",
            "processingScope",
            "Processing",
            "global").succeeded());
    graph.addEdge({
            "boundary", "time", "shaper", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "shaper", "time", "delay", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delay", "time", "out", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });

    const auto result = GraphCompiler().compile(graph);

    REQUIRE(result.succeeded());
    REQUIRE(findStep(result.plan, "voiceTerminal").ownershipScope
            == RuntimeOwnershipScope::SynthVoice);
    REQUIRE(findStep(result.plan, "boundary").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(findStep(result.plan, "shaper").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(findStep(result.plan, "delay").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(findStep(result.plan, "out").ownershipScope
            == RuntimeOwnershipScope::Global);
    REQUIRE(result.plan.voiceMixBufferIndices.size() == 1);
    REQUIRE(result.plan.voiceMixBufferIndices.front()
            == findStep(result.plan, "voiceTerminal").outputs.front().bufferIndex);
    REQUIRE(result.plan.globalInputBufferIndex
            == findStep(result.plan, "boundary").outputs.front().bufferIndex);
}

TEST_CASE("Voice Context articulation policy reaches pitch and volume envelope dependencies",
        "[cycle-v2][graph][voice-context][articulation]") {
    GraphNodeFactory factory;
    GraphNodeStateEditor state;
    GraphEditor editor;
    NodeGraph graph;
    for (const auto& entry : {
            std::pair { NodeKind::VoiceContext, "voice" },
            std::pair { NodeKind::VoiceContext, "inactive" },
            std::pair { NodeKind::TrilinearMesh, "mesh" },
            std::pair { NodeKind::Envelope, "pitchEnvelope" },
            std::pair { NodeKind::Envelope, "volumeEnvelope" },
            std::pair { NodeKind::Multiply, "multiply" } }) {
        graph.addNode(factory.createNode(entry.first, entry.second, {}));
    }
    REQUIRE(state.setNodeParameter(graph, "pitchEnvelope", "purpose", "Purpose", "pitch").succeeded());
    REQUIRE(state.setNodeParameter(graph, "volumeEnvelope", "purpose", "Purpose", "volume").succeeded());
    REQUIRE(editor.connect(graph, { "voice", "context", false }, { "mesh", "context", true }).succeeded());
    REQUIRE(editor.connect(graph, { "pitchEnvelope", "env", false }, { "voice", "pitch", true }).succeeded());
    REQUIRE(editor.connect(graph, { "mesh", "out", false }, { "multiply", "left", true }).succeeded());
    REQUIRE(editor.connect(graph, { "volumeEnvelope", "env", false }, { "multiply", "right", true }).succeeded());

    GraphCompiler compiler;
    auto compiled = compiler.compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE_FALSE(findStep(compiled.plan, "pitchEnvelope").liveEnvelopeMorph);
    REQUIRE_FALSE(findStep(compiled.plan, "volumeEnvelope").liveEnvelopeMorph);

    REQUIRE(state.setNodeParameter(graph, "voice", "envelopeModulation", "Envelope Modulation", "live").succeeded());
    REQUIRE(state.setNodeParameter(graph, "voice", "noteMode", "Note Mode", "legato").succeeded());
    REQUIRE(state.setNodeParameter(graph, "voice", "portamento", "Portamento", "1").succeeded());
    REQUIRE(state.setNodeParameter(graph, "voice", "portamentoSeconds", "Glide Time", "0.075").succeeded());
    compiled = compiler.compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(findStep(compiled.plan, "pitchEnvelope").liveEnvelopeMorph);
    REQUIRE(findStep(compiled.plan, "volumeEnvelope").liveEnvelopeMorph);
    const auto active = std::find_if(compiled.plan.voiceContexts.begin(), compiled.plan.voiceContexts.end(),
            [](const auto& context) { return context.nodeId == "voice"; });
    REQUIRE(active != compiled.plan.voiceContexts.end());
    REQUIRE(active->monophonicLegato);
    REQUIRE(active->portamento);
    REQUIRE(active->portamentoSeconds == Catch::Approx(0.075f));

    REQUIRE(state.setNodeParameter(graph, "voice", "envelopeModulation", "Envelope Modulation", "latched").succeeded());
    compiler.refreshVoiceContexts(graph, compiled.plan);
    REQUIRE_FALSE(findStep(compiled.plan, "pitchEnvelope").liveEnvelopeMorph);
    REQUIRE_FALSE(findStep(compiled.plan, "volumeEnvelope").liveEnvelopeMorph);
}
