#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "Graph/GraphCompiler.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/GraphPresentationModel.h"
#include "Runtime/GraphPreviewExecutor.h"
#include "Runtime/NodePreviewProcessor.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include <algorithm>
#include <cmath>

using namespace CycleV2;

namespace {

const GraphExecutionStep& findStep(
        const GraphExecutionPlan& plan,
        const String& nodeId) {
    const auto found = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [&](const GraphExecutionStep& step) { return step.nodeId == nodeId; });
    REQUIRE(found != plan.steps.end());
    return *found;
}

const NodePreviewResult& findPreview(const GraphPreviewResult& result, const String& nodeId) {
    const auto found = std::find_if(
            result.nodes.begin(),
            result.nodes.end(),
            [&](const NodePreviewResult& preview) {
                return preview.nodeId == nodeId;
            });

    REQUIRE(found != result.nodes.end());
    return *found;
}

const GraphPreviewResult::SignalProbePreview& findProbePreview(
        const GraphPreviewResult& result,
        const String& probeId) {
    const auto found = std::find_if(
            result.probes.begin(),
            result.probes.end(),
            [&](const auto& preview) {
                return preview.probeId == probeId;
            });

    REQUIRE(found != result.probes.end());
    return *found;
}

const NodeAudioResult& findAudio(const GraphAudioResult& result, const String& nodeId) {
    const auto found = std::find_if(
            result.nodes.begin(),
            result.nodes.end(),
            [&](const NodeAudioResult& node) {
                return node.nodeId == nodeId;
            });

    REQUIRE(found != result.nodes.end());
    return *found;
}

const SignalPayload& outputForPort(const NodeAudioResult& node, const String& portId) {
    const auto found = std::find_if(
            node.outputs.begin(),
            node.outputs.end(),
            [&](const std::pair<String, SignalPayload>& output) {
                return output.first == portId;
            });

    REQUIRE(found != node.outputs.end());
    return found->second;
}

float peakOf(const SignalBlock& block) {
    if (block.samples.empty()) {
        return 0.f;
    }

    const auto extrema = std::minmax_element(block.samples.begin(), block.samples.end());
    return jmax(std::abs(*extrema.first), std::abs(*extrema.second));
}

template<typename Values>
float absoluteSum(const Values& values) {
    float sum = 0.f;

    for (const float value : values) {
        sum += value >= 0.f ? value : -value;
    }

    return sum;
}

template<typename Values>
bool allFinite(const Values& values) {
    return std::all_of(values.begin(), values.end(), [](float value) {
        return std::isfinite(value);
    });
}

void requireFinite(const SignalPayload& payload) {
    REQUIRE(allFinite(payload.block.samples));
    if (payload.isStereo()) {
        REQUIRE(allFinite(payload.secondaryBlock.samples));
    }
}

template<typename LeftValues, typename RightValues>
float absoluteDifferenceSum(const LeftValues& left, const RightValues& right) {
    REQUIRE(left.size() == right.size());

    float sum = 0.f;
    for (size_t i = 0; i < left.size(); ++i) {
        const float diff = left[i] - right[i];
        sum += diff >= 0.f ? diff : -diff;
    }

    return sum;
}

template<typename Values>
float interColumnDifferenceSum(
        const Values& values,
        size_t columns,
        size_t rows) {
    REQUIRE(columns > 1);
    REQUIRE(values.size() == columns * rows);

    float difference = 0.f;
    for (size_t column = 1; column < columns; ++column) {
        const size_t previous = (column - 1) * rows;
        const size_t current = column * rows;
        for (size_t row = 0; row < rows; ++row) {
            difference += std::abs(values[current + row] - values[previous + row]);
        }
    }
    return difference;
}

float columnDifference(
        const SignalTraversalGrid& grid,
        size_t leftColumn,
        size_t rightColumn) {
    REQUIRE(grid.isValid());
    REQUIRE(leftColumn < grid.columns);
    REQUIRE(rightColumn < grid.columns);

    float sum = 0.f;
    for (size_t row = 0; row < grid.rows; ++row) {
        const float diff = grid.values[leftColumn * grid.rows + row]
                - grid.values[rightColumn * grid.rows + row];
        sum += diff >= 0.f ? diff : -diff;
    }

    return sum;
}

float maximumAbsoluteColumnMean(const SignalTraversalGrid& grid) {
    REQUIRE(grid.isValid());

    float maximum = 0.f;
    for (size_t column = 0; column < grid.columns; ++column) {
        float sum = 0.f;
        for (size_t row = 0; row < grid.rows; ++row) {
            sum += grid.values[column * grid.rows + row];
        }
        maximum = std::max(maximum, std::abs(sum / (float) grid.rows));
    }
    return maximum;
}

void requireGridDeltaEquals(
        const SignalTraversalGrid& after,
        const SignalTraversalGrid& before,
        const SignalTraversalGrid& delta) {
    REQUIRE(after.columns == before.columns);
    REQUIRE(after.rows == before.rows);
    REQUIRE(delta.columns == after.columns);
    REQUIRE(delta.rows == after.rows);

    float maxError = 0.f;
    for (size_t i = 0; i < after.columns * after.rows; ++i) {
        const float error = std::abs(after.values[i] - before.values[i] - delta.values[i]);
        maxError = std::max(maxError, error);
    }

    REQUIRE(maxError < 1.0e-5f);
}

void requireMagnitudeGridAddEquals(
        const SignalTraversalGrid& after,
        const SignalTraversalGrid& before,
        const SignalTraversalGrid& delta) {
    REQUIRE(after.columns == before.columns);
    REQUIRE(after.rows == before.rows);
    REQUIRE(delta.columns == after.columns);
    REQUIRE(delta.rows == after.rows);

    float maxError = 0.f;
    for (size_t i = 0; i < after.columns * after.rows; ++i) {
        const float expected = jmax(0.f, before.values[i] + delta.values[i]);
        const float error = std::abs(after.values[i] - expected);
        maxError = std::max(maxError, error);
    }

    REQUIRE(maxError < 1.0e-5f);
}

Node previewNode(String id, NodeKind kind, std::vector<Port> inputs, std::vector<Port> outputs) {
    return {
        id,
        kind,
        {},
        {},
        {},
        std::move(inputs),
        std::move(outputs)
    };
}

NodeGraph previewlessChain(size_t processorCount) {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 0.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::Waveshaper, "shape", { 100.f, 0.f }));
    graph.addEdge({ "wave", "out", "shape", "time", PortDomain::TimeSignal, ConnectionKind::Signal });

    String sourceId = "shape";
    String sourcePort = "time";
    for (size_t i = 0; i < processorCount; ++i) {
        const String nodeId = "delay" + String((int) i);
        graph.addNode(factory.createNode(NodeKind::Delay, nodeId, { (float) i * 100.f, 0.f }));
        graph.addEdge({ sourceId, sourcePort, nodeId, "time", PortDomain::TimeSignal, ConnectionKind::Signal });
        sourceId = nodeId;
        sourcePort = "time";
    }
    return graph;
}

TEST_CASE("Graph preview executor renders probes from audio traversal grids", "[cycle-v2][runtime]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", { 0.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", { 240.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", { 760.f, 0.f }));
    graph.addEdge({ "voice", "context", "mesh", "context", PortDomain::DomainContext, ConnectionKind::Signal });
    graph.addEdge({ "mesh", "out", "fft", "time", PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addSignalProbe({ "probe", "mesh", "out", "fft", "time", "Mesh", 0.5f, 0 });

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 6);
    const auto result = GraphPreviewExecutor().render(
            compileResult.plan, audio, graph.getSignalProbes(), 6);
    const auto& meshAudio = findAudio(audio, "mesh");
    const auto& spy = findProbePreview(result, "probe");

    REQUIRE(meshAudio.output.traversalGrid.isValid());
    REQUIRE(spy.connected);
    REQUIRE(spy.gridColumns == meshAudio.output.traversalGrid.columns);
    REQUIRE(spy.gridRows == meshAudio.output.traversalGrid.rows);
    REQUIRE(spy.domain == meshAudio.output.traversalGrid.metadata.valueDomain);
    REQUIRE(spy.values == meshAudio.output.traversalGrid.values);
}

TEST_CASE("Trimesh preview reuses a compatible captured traversal", "[cycle-v2][runtime][complexity]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", { 0.f, 0.f }));

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());
    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 16);

    const auto reused = GraphPreviewExecutor().render(compileResult.plan, audio, 16);
    REQUIRE(reused.reusedCapturedTraversalCount == 1);
    REQUIRE(findPreview(reused, "mesh").gridRows == 16);
    REQUIRE(findPreview(reused, "mesh").gridColumns == 8);

    const auto distinctResolution = GraphPreviewExecutor().render(
            compileResult.plan, audio, 12);
    REQUIRE(distinctResolution.reusedCapturedTraversalCount == 1);
    REQUIRE(findPreview(distinctResolution, "mesh").gridRows == 16);
}

TEST_CASE("Graph preview executor updates mesh spy traversal grids from typed edits", "[cycle-v2][runtime]") {
    GraphNodeFactory factory;
    NodeGraph baselineGraph;
    NodeGraph editedGraph;

    auto addGraph = [&factory](NodeGraph& graph, NodeModelStatePtr model) {
        auto mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", { 0.f, 0.f });
        if (model != nullptr) {
            mesh.model = std::move(model);
        }

        graph.addNode(mesh);
        graph.addSignalProbe({ "probe", "mesh", "out", {}, {}, "Mesh", 0.5f, 0 });
    };

    addGraph(baselineGraph, {});
    auto editedMesh = TrimeshMeshFactory::createDefaultMesh("PreviewTopology");
    editedMesh->getVerts()[0]->values[Vertex::Amp] = 0.05f;
    editedMesh->getVerts()[1]->values[Vertex::Amp] = 0.95f;
    editedMesh->getVerts()[2]->values[Vertex::Phase] = 0.44f;
    addGraph(editedGraph, TrimeshNodeModelState::copyOf(*editedMesh, 2));
    editedMesh->destroy();

    const auto baselineCompile = GraphCompiler().compile(baselineGraph);
    const auto editedCompile = GraphCompiler().compile(editedGraph);
    REQUIRE(baselineCompile.succeeded());
    REQUIRE(editedCompile.succeeded());

    const auto baselineAudio = GraphAudioExecutor().process(baselineGraph, baselineCompile.plan, 128);
    const auto editedAudio = GraphAudioExecutor().process(editedGraph, editedCompile.plan, 128);
    const auto baselinePreview = GraphPreviewExecutor().render(
            baselineCompile.plan, baselineAudio, baselineGraph.getSignalProbes(), 40);
    const auto editedPreview = GraphPreviewExecutor().render(
            editedCompile.plan, editedAudio, editedGraph.getSignalProbes(), 40);
    const auto& baselineMeshPreview = findPreview(baselinePreview, "mesh");
    const auto& editedMeshPreview = findPreview(editedPreview, "mesh");
    const auto& baselineSpy = findProbePreview(baselinePreview, "probe");
    const auto& editedSpy = findProbePreview(editedPreview, "probe");

    REQUIRE(absoluteDifferenceSum(editedMeshPreview.primary, baselineMeshPreview.primary) > 0.01f);
    REQUIRE(baselineSpy.values == findAudio(baselineAudio, "mesh").output.traversalGrid.values);
    REQUIRE(editedSpy.values == findAudio(editedAudio, "mesh").output.traversalGrid.values);
    REQUIRE(absoluteDifferenceSum(editedSpy.values, baselineSpy.values) > 0.01f);
}

TEST_CASE("Graph preview executor renders FFT probe previews from audio traversal grids", "[cycle-v2][runtime]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 0.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", { 260.f, 0.f }));
    graph.addEdge({ "wave", "out", "fft", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addSignalProbe({ "magProbe", "fft", "mag", {}, {}, "Magnitude", 0.5f, 0 });
    graph.addSignalProbe({ "phaseProbe", "fft", "phase", {}, {}, "Phase", 0.5f, 1 });

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto result = GraphPreviewExecutor().render(
            compileResult.plan, audio, graph.getSignalProbes(), 40);
    const auto& fft = findAudio(audio, "fft");
    const auto& magnitude = outputForPort(fft, "mag");
    const auto& phase = outputForPort(fft, "phase");
    const auto& magSpy = findProbePreview(result, "magProbe");
    const auto& phaseSpy = findProbePreview(result, "phaseProbe");

    REQUIRE(magnitude.traversalGrid.isValid());
    REQUIRE(phase.traversalGrid.isValid());
    REQUIRE(absoluteSum(magnitude.traversalGrid.values) > 0.01f);
    REQUIRE(absoluteSum(phase.traversalGrid.values) > 0.01f);
    REQUIRE(magSpy.domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(phaseSpy.domain == PortDomain::SpectralPhaseSignal);
    REQUIRE(magSpy.gridColumns == magnitude.traversalGrid.columns);
    REQUIRE(magSpy.gridRows == magnitude.traversalGrid.rows);
    REQUIRE(phaseSpy.gridColumns == phase.traversalGrid.columns);
    REQUIRE(phaseSpy.gridRows == phase.traversalGrid.rows);
    REQUIRE(magSpy.frequencySampling == TraversalGridFrequencySampling::LinearBins);
    REQUIRE(phaseSpy.frequencySampling == TraversalGridFrequencySampling::LinearBins);
    REQUIRE(magSpy.values == magnitude.traversalGrid.values);
    REQUIRE(phaseSpy.values == phase.traversalGrid.values);
}

TEST_CASE("Graph preview executor renders every probe in the bundled spy graph", "[cycle-v2][runtime]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File spyGraph = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("resources")
            .getChildFile("with-spies.cyclegraph");

    REQUIRE(spyGraph.existsAsFile());

    const NodeGraph graph = GraphSerializer().fromJsonString(spyGraph.loadFileAsString());
    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto result = GraphPreviewExecutor().render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            96);
    const auto& fftMagnitude = outputForPort(findAudio(audio, "fft"), "mag");
    const auto& magMesh = findAudio(audio, "magMesh").output;
    const auto& addMag = findAudio(audio, "addMag").output;
    const auto& addSpy = findProbePreview(result, "probe6");

    const StringArray probeIds { "probe", "probe2", "probe3", "probe4", "probe5", "probe6", "probe7", "probe8" };
    for (const auto& probeId : probeIds) {
        const auto& spy = findProbePreview(result, probeId);
        INFO("probe id: " << probeId);
        REQUIRE(spy.connected);
        REQUIRE(spy.gridColumns > 0);
        REQUIRE(spy.gridRows > 0);
        REQUIRE(spy.values.size() == spy.gridColumns * spy.gridRows);
        REQUIRE(absoluteSum(spy.values) > 0.01f);
    }

    REQUIRE(absoluteDifferenceSum(
            findProbePreview(result, "probe2").values,
            findProbePreview(result, "probe6").values) > 0.01f);
    REQUIRE(magMesh.traversalGrid.metadata.valueDomain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(magMesh.traversalGrid.metadata.rowAxis == TraversalGridAxis::Frequency);
    REQUIRE(magMesh.traversalGrid.metadata.frequencySampling
            == TraversalGridFrequencySampling::LinearBins);
    REQUIRE(columnDifference(magMesh.traversalGrid, 0, magMesh.traversalGrid.columns - 1) > 0.01f);
    REQUIRE(*std::min_element(addMag.traversalGrid.values.begin(), addMag.traversalGrid.values.end()) >= 0.f);
    SignalTraversalGrid transferredMesh = magMesh.traversalGrid;
    const auto& addStep = findStep(compileResult.plan, "addMag");
    const auto transferInput = std::find_if(
            addStep.inputs.begin(),
            addStep.inputs.end(),
            [](const GraphStepInput& input) { return input.sourceNodeId == "magMesh"; });
    REQUIRE(transferInput != addStep.inputs.end());
    const auto transfer = resolveSpectralMagnitudeTransfer(
            compileResult.plan,
            transferInput->magnitudeTransfer);
    for (size_t column = 0; column < transferredMesh.columns; ++column) {
        applySpectralMagnitudeTransfer(
                {
                        transferredMesh.values.data() + column * transferredMesh.rows,
                        (int) transferredMesh.rows
                },
                transfer,
                0,
                (int) transferredMesh.rows);
    }
    requireMagnitudeGridAddEquals(
            addMag.traversalGrid,
            fftMagnitude.traversalGrid,
            transferredMesh);
    REQUIRE(addSpy.gridColumns == addMag.traversalGrid.columns);
    REQUIRE(addSpy.gridRows == addMag.traversalGrid.rows);
    REQUIRE(addSpy.frequencySampling == TraversalGridFrequencySampling::LinearBins);
    REQUIRE(absoluteDifferenceSum(addSpy.values, addMag.traversalGrid.values) < 1.0e-5f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Bundled spy graph Reverb capture remains finite at automation block size",
        "[cycle-v2][runtime][reverb]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File spyGraph = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("resources")
            .getChildFile("with-spies.cyclegraph");

    REQUIRE(spyGraph.existsAsFile());

    const NodeGraph graph = GraphSerializer().fromJsonString(spyGraph.loadFileAsString());
    GraphPresentationModel presentation;
    REQUIRE(presentation.refresh(graph, 1));
    const GraphAudioResult audio = presentation.captureAudio(graph, 2048);
    requireFinite(findAudio(audio, "multiply").output);
    requireFinite(findAudio(audio, "reverb").output);
    requireFinite(audio.output);
  #endif
}

TEST_CASE("Stengah spies render the exact output selected by each probe",
        "[cycle-v2][runtime][probe][presets]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("stengah.cyclegraph");
    REQUIRE(preset.existsAsFile());

    NodeGraph graph = GraphSerializer().fromJsonString(preset.loadFileAsString());
    graph.addSignalProbe({
            "regressionMagnitude", "magnitudeLayer1", "out", {}, {}, "Magnitude", 0.5f, 2 });
    graph.addSignalProbe({
            "regressionIfft", "ifft", "time", {}, {}, "IFFT", 0.5f, 3 });
    graph.addSignalProbe({
            "regressionVolume", "volumeMultiply", "out", {}, {}, "Volume", 0.5f, 4 });
    graph.addSignalProbe({
            "regressionPhaseOp", "phaseOp2", "out", {}, {}, "Phase Op", 0.5f, 5 });
    graph.addSignalProbe({
            "regressionPhaseMesh", "phaseLayer2", "out", {}, {}, "Phase Mesh", 0.5f, 6 });
    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto result = GraphPreviewExecutor().render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            40);

    REQUIRE(result.probes.size() == graph.getSignalProbes().size());
    for (size_t probeIndex = 0; probeIndex < result.probes.size(); ++probeIndex) {
        const auto& authoredProbe = graph.getSignalProbes()[probeIndex];
        const auto& probe = result.probes[probeIndex];
        const auto& expected = outputForPort(
                findAudio(audio, authoredProbe.sourceNodeId),
                authoredProbe.sourcePortId);
        const auto& sourceAudio = findAudio(audio, authoredProbe.sourceNodeId);
        const auto& compiledProbe = compileResult.plan.signalProbes[probeIndex];
        const auto outputIndex = static_cast<size_t>(compiledProbe.sourceOutputIndex);
        const SignalTraversalGrid& expectedProbeGrid = outputIndex
                        < sourceAudio.probeTraversalGrids.size()
                ? sourceAudio.probeTraversalGrids[outputIndex]
                : expected.traversalGrid;
        INFO("probe id: " << probe.probeId);
        INFO("source: " << authoredProbe.sourceNodeId << "." << authoredProbe.sourcePortId);
        INFO("compiled source: "
                << compileResult.plan.steps[static_cast<size_t>(compiledProbe.sourceStepIndex)].nodeId
                << " output index " << compiledProbe.sourceOutputIndex);
        REQUIRE(expectedProbeGrid.isValid());
        REQUIRE(probe.connected);
        REQUIRE(probe.domain == expectedProbeGrid.metadata.valueDomain);
        const bool matchesExpectedOutput = probe.values == expectedProbeGrid.values;
        REQUIRE(matchesExpectedOutput);
        if (probe.sourceRole == PreviewModuleRole::MeshSurface) {
            const auto& sourcePreview = findPreview(result, authoredProbe.sourceNodeId);
            REQUIRE(sourcePreview.primary == probe.values);
            REQUIRE(sourcePreview.gridColumns == probe.gridColumns);
            REQUIRE(sourcePreview.gridRows == probe.gridRows);
        }
        REQUIRE(absoluteSum(probe.values) > 1.0e-5f);
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Icycle spies preserve traversal change across voice time",
        "[cycle-v2][runtime][probe][presets][icycle]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("Icycle.cyclegraph");
    REQUIRE(preset.existsAsFile());

    const NodeGraph graph = GraphSerializer().fromJsonString(preset.loadFileAsString());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    constexpr size_t frameCount = 128;
    const auto audio = GraphAudioExecutor().process(graph, compiled.plan, frameCount);
    const auto previews = GraphPreviewExecutor().render(
            compiled.plan,
            audio,
            graph.getSignalProbes(),
            frameCount);

    for (const String& nodeId : {
            "scratchEnvelope1",
            "timeLayer1",
            "magnitudeLayer1",
            "magnitudeLayer2",
            "phaseLayer1",
            "phaseLayer2" }) {
        const auto& grid = findAudio(audio, nodeId).output.traversalGrid;
        REQUIRE(grid.isValid());
        const float difference = interColumnDifferenceSum(
                grid.values,
                grid.columns,
                grid.rows);
        INFO("Traversal node: " << nodeId << ", inter-column difference: " << difference);
        CHECK(difference > 0.01f);
    }

    for (const auto& probe : previews.probes) {
        const float difference = interColumnDifferenceSum(
                probe.values,
                probe.gridColumns,
                probe.gridRows);
        INFO("Probe: " << probe.probeId << ", inter-column difference: " << difference);
        CHECK(difference > 0.01f);
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Pwm Lead Spy preserves looping scratch and composed Unison lanes",
        "[cycle-v2][runtime][probe][presets][scratch][unison]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("pwm-lead.cyclegraph");
    REQUIRE(preset.existsAsFile());

    NodeGraph graph = GraphSerializer().fromJsonString(preset.loadFileAsString());
    REQUIRE(graph.findSignalProbe("probe") != nullptr);
    const auto render = [](const NodeGraph& graphToRender) {
        const auto compiled = GraphCompiler().compile(graphToRender);
        REQUIRE(compiled.succeeded());
        const auto audio = GraphAudioExecutor().process(
                graphToRender,
                compiled.plan,
                512);
        const auto preview = GraphPreviewExecutor().render(
                compiled.plan,
                audio,
                graphToRender.getSignalProbes(),
                512);
        return std::pair<GraphAudioResult, GraphPreviewResult> {
                std::move(audio),
                std::move(preview)
        };
    };

    const auto enabledPlan = GraphCompiler().compile(graph);
    REQUIRE(enabledPlan.succeeded());
    REQUIRE(enabledPlan.plan.voiceContexts.front().lanes.order == 8);
    const auto withUnison = render(graph);
    const auto requireChangingSecondHalf = [](const SignalTraversalGrid& grid) {
        REQUIRE(grid.isValid());
        const size_t half = grid.columns / 2;
        const std::vector<float> secondHalf(
                grid.values.begin() + (int) (half * grid.rows),
                grid.values.end());
        REQUIRE(interColumnDifferenceSum(
                secondHalf,
                grid.columns - half,
                grid.rows) > 0.01f);
    };
    requireChangingSecondHalf(findAudio(
            withUnison.first,
            "scratchEnvelope1").output.traversalGrid);
    requireChangingSecondHalf(findAudio(
            withUnison.first,
            "timeLayer1").output.traversalGrid);

    const auto& composed = findProbePreview(withUnison.second, "probe");
    REQUIRE(composed.connected);
    REQUIRE(composed.domain == PortDomain::TimeSignal);
    REQUIRE(maximumAbsoluteColumnMean(findAudio(
            withUnison.first,
            "ifft").output.traversalGrid) < 1.0e-5f);
    REQUIRE(maximumAbsoluteColumnMean(findAudio(
            withUnison.first,
            "volumeMultiply").output.traversalGrid) < 1.0e-5f);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "unison",
            "enabled",
            "Enabled",
            "0").succeeded());
    const auto singleLanePlan = GraphCompiler().compile(graph);
    REQUIRE(singleLanePlan.succeeded());
    REQUIRE_FALSE(singleLanePlan.plan.voiceContexts.front().unison->isEnabled());
    const auto withoutUnison = render(graph);
    const auto& singleLane = findProbePreview(withoutUnison.second, "probe");
    REQUIRE(singleLane.connected);
    REQUIRE(absoluteDifferenceSum(composed.values, singleLane.values) > 0.01f);
    REQUIRE(findAudio(withUnison.first, "magnitudeLayer1").output.traversalGrid.values
            == findAudio(withoutUnison.first, "magnitudeLayer1").output.traversalGrid.values);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Bundled FFT diagnostic graph preserves its sawtooth probe through IFFT",
        "[cycle-v2][runtime][fft][probe]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File diagnosticGraph = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("resources")
            .getChildFile("fft-sawtooth.cyclegraph");
    REQUIRE(diagnosticGraph.existsAsFile());

    const NodeGraph graph = GraphSerializer().fromJsonString(
            diagnosticGraph.loadFileAsString());
    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const GraphAudioResult audio = GraphAudioExecutor().process(
            graph,
            compileResult.plan,
            128);
    const GraphPreviewResult previews = GraphPreviewExecutor().render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            128);
    const auto& source = findProbePreview(previews, "sawProbe");
    const auto& magnitude = findProbePreview(previews, "magnitudeProbe");
    const auto& roundTrip = findProbePreview(previews, "roundTripProbe");

    REQUIRE(source.connected);
    REQUIRE(magnitude.connected);
    REQUIRE(roundTrip.connected);
    REQUIRE(magnitude.domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(roundTrip.values.size() == source.values.size());

    const float fundamental = magnitude.values[1];
    float maximumFundamentalVariation = 0.f;
    float maximumHarmonicRatioError = 0.f;

    for (size_t column = 0; column < magnitude.gridColumns; ++column) {
        const size_t offset = column * magnitude.gridRows;
        const float columnFundamental = magnitude.values[offset + 1];
        maximumFundamentalVariation = jmax(
                maximumFundamentalVariation,
                std::abs(columnFundamental - fundamental));

        for (size_t harmonic = 2; harmonic <= 8; ++harmonic) {
            maximumHarmonicRatioError = jmax(
                    maximumHarmonicRatioError,
                    std::abs(
                            magnitude.values[offset + harmonic] / columnFundamental
                            - 1.f / (float) harmonic));
        }
    }

    REQUIRE(maximumFundamentalVariation < 0.002f);
    REQUIRE(maximumHarmonicRatioError < 0.002f);

    float maximumReconstructionError = 0.f;
    for (size_t column = 0; column < source.gridColumns; ++column) {
        const size_t offset = column * source.gridRows;
        float sum = 0.f;
        for (size_t row = 0; row < source.gridRows; ++row) {
            sum += source.values[offset + row];
        }
        const float sourceMean = sum / (float) source.gridRows;
        for (size_t row = 0; row < source.gridRows; ++row) {
            maximumReconstructionError = jmax(
                    maximumReconstructionError,
                    std::abs(roundTrip.values[offset + row]
                            - 0.5f * (source.values[offset + row] - sourceMean)));
        }
    }
    REQUIRE(maximumReconstructionError < 1.0e-5f);
  #endif
}

TEST_CASE("Graph preview executor captures a probe after Reverb", "[cycle-v2][runtime][probe]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::Reverb, "reverb", { 300.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", { 600.f, 0.f }));
    graph.addEdge({ "wave", "out", "reverb", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({ "reverb", "time", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 1, 0.5f).succeeded());

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());
    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto previews = GraphPreviewExecutor().render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            96);

    const auto& probe = findProbePreview(previews, graph.getSignalProbes().front().id);
    REQUIRE(probe.connected);
    REQUIRE(probe.gridColumns > 0);
    REQUIRE(probe.gridRows > 0);
    REQUIRE_FALSE(probe.values.empty());
}

TEST_CASE("Graph preview executor meters the captured Output payload", "[cycle-v2][runtime][ui]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", { 300.f, 0.f }));
    graph.addEdge({ "wave", "out", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());
    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto previews = GraphPreviewExecutor().render(compileResult.plan, audio, 4);
    const auto& outputAudio = findAudio(audio, "out").output;
    const auto& outputPreview = findPreview(previews, "out");

    REQUIRE(outputPreview.role == PreviewModuleRole::OutputMeters);
    REQUIRE(outputPreview.primary.size() == 4);
    REQUIRE(outputPreview.secondary.size() == 4);
    REQUIRE(outputPreview.primary.front() == Catch::Approx(peakOf(outputAudio.block)));
    const SignalBlock& right = outputAudio.isStereo()
            ? outputAudio.secondaryBlock
            : outputAudio.block;
    REQUIRE(outputPreview.secondary.front() == Catch::Approx(peakOf(right)));
}

TEST_CASE("Graph preview executor captures a probe after splicing Reverb into the demo output",
        "[cycle-v2][runtime][probe]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    GraphNodeFactory factory;
    graph.addNode(factory.createNode(NodeKind::Reverb, "reverb", { 2900.f, 500.f }));

    const auto outputEdge = std::find_if(graph.getEdges().begin(), graph.getEdges().end(), [](const auto& edge) {
        return edge.sourceNodeId == "globalInput" && edge.destNodeId == "out";
    });
    REQUIRE(outputEdge != graph.getEdges().end());
    const size_t outputEdgeIndex = (size_t) std::distance(graph.getEdges().begin(), outputEdge);
    REQUIRE(GraphEditor().spliceNodeIntoEdge(graph, outputEdgeIndex, "reverb").succeeded());

    const auto reverbEdge = std::find_if(graph.getEdges().begin(), graph.getEdges().end(), [](const auto& edge) {
        return edge.sourceNodeId == "reverb" && edge.destNodeId == "out";
    });
    REQUIRE(reverbEdge != graph.getEdges().end());
    const size_t reverbEdgeIndex = (size_t) std::distance(graph.getEdges().begin(), reverbEdge);
    REQUIRE(GraphEditor().toggleSignalProbe(graph, reverbEdgeIndex, 0.5f).succeeded());

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());
    const auto audio = GraphAudioExecutor().process(graph, compileResult.plan, 128);
    const auto previews = GraphPreviewExecutor().render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            96);

    const auto& probe = findProbePreview(previews, graph.getSignalProbes().back().id);
    REQUIRE(probe.connected);
    REQUIRE(probe.gridColumns > 0);
    REQUIRE(probe.gridRows > 0);
}

TEST_CASE(
        "Graph preview address lookup scales with compiled inputs",
        "[cycle-v2][runtime][complexity]") {
    for (const size_t processorCount : { 8u, 16u, 32u }) {
        const auto compileResult = GraphCompiler().compile(previewlessChain(processorCount));
        REQUIRE(compileResult.succeeded());

        const auto result = GraphPreviewExecutor().render(compileResult.plan, 16);
        INFO("processor count: " << processorCount);
        REQUIRE(findPreview(result, "shape").primary.size() == 16);
        REQUIRE(result.addressLookupCount == processorCount + 1);
        REQUIRE(result.aliasedInputCount == processorCount);
    }
}

}

TEST_CASE("Graph preview executor renders previewable compiled nodes", "[cycle-v2][runtime]") {
    const auto compileResult = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compileResult.succeeded());

    const auto result = GraphPreviewExecutor().render(compileResult.plan, 4);

    REQUIRE_FALSE(result.nodes.empty());
    REQUIRE(findPreview(result, "waveMesh").role == PreviewModuleRole::MeshSurface);
    REQUIRE(findPreview(result, "waveMesh").primary.size() == 32);
    REQUIRE(findPreview(result, "waveMesh").secondary.size() == 4);
    REQUIRE(findPreview(result, "waveMesh").gridColumns == 8);
    REQUIRE(findPreview(result, "waveMesh").gridRows == 4);
    REQUIRE(findPreview(result, "waveMesh").domain == PortDomain::TimeSignal);
    REQUIRE(findPreview(result, "waveMesh").contentRevision != 0);
    REQUIRE(findPreview(result, "env").role == PreviewModuleRole::Envelope);
    REQUIRE(findPreview(result, "out").role == PreviewModuleRole::OutputMeters);
    REQUIRE(findPreview(result, "out").primary == std::vector<float>(4, 0.f));
    REQUIRE(findPreview(result, "out").secondary == std::vector<float>(4, 0.f));
}

TEST_CASE("Incremental preview rendering preserves clean cached nodes",
        "[cycle-v2][runtime][incremental][complexity]") {
    const NodeGraph graph = NodeGraph::createDemoGraph();
    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    GraphAudioExecutor audioExecutor;
    const GraphAudioResult audio = audioExecutor.process(graph, compileResult.plan, 32);
    GraphPreviewExecutor previewExecutor;
    GraphPreviewResult result = previewExecutor.render(
            compileResult.plan,
            audio,
            graph.getSignalProbes(),
            16);
    const auto cleanBefore = findPreview(result, "waveMesh").primary;
    const uint64_t cleanRevision = findPreview(result, "waveMesh").contentRevision;
    const uint64_t dirtyRevision = findPreview(result, "env").contentRevision;

    GraphAudioResultView audioView;
    audioView.previewReleaseDuration = audio.previewReleaseDuration;
    for (const auto& node : audio.nodes) {
        audioView.nodes.push_back(&node);
    }
    previewExecutor.renderIncremental(
            compileResult.plan,
            audioView,
            graph.getSignalProbes(),
            { "env" },
            16,
            result);

    REQUIRE(result.renderedNodeCount == 1);
    REQUIRE(findPreview(result, "waveMesh").primary == cleanBefore);
    REQUIRE(findPreview(result, "waveMesh").contentRevision == cleanRevision);
    REQUIRE(findPreview(result, "env").contentRevision == dirtyRevision);
}

TEST_CASE("Graph preview executor skips non-preview utility nodes", "[cycle-v2][runtime]") {
    const auto compileResult = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compileResult.succeeded());

    const auto result = GraphPreviewExecutor().render(compileResult.plan, 4);

    REQUIRE(std::none_of(
            result.nodes.begin(),
            result.nodes.end(),
            [](const NodePreviewResult& preview) {
                return preview.nodeId == "fft" || preview.nodeId == "ifft" || preview.nodeId == "multiply";
            }));
}

TEST_CASE("Graph preview executor passes parameters to preview processors", "[cycle-v2][runtime]") {
    GraphNodeFactory factory;
    NodeGraph graph;

    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 0.f, 0.f }));
    graph.replaceNodeParameters("wave", { { "amplitude", "Amplitude", "0.5" } });

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto result = GraphPreviewExecutor().render(compileResult.plan, 3);

    REQUIRE(findPreview(result, "wave").primary == std::vector<float> { 0.f, 0.5f, 0.f });
}

TEST_CASE("Mesh preview processor uses non-cyclic rendering for spectral outputs", "[cycle-v2][runtime]") {
    NodePreviewProcessorFactory factory;
    auto timeProcessor = factory.create(PreviewModuleRole::MeshSurface);
    auto spectralProcessor = factory.create(PreviewModuleRole::MeshSurface);

    PreviewProcessContext timeContext;
    timeContext.pointCount = 12;
    timeContext.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };

    PreviewProcessContext spectralContext;
    spectralContext.pointCount = 12;
    spectralContext.outputPorts = {
            { "out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo }
    };

    timeProcessor->render(timeContext);
    spectralProcessor->render(spectralContext);

    REQUIRE(timeContext.secondary.size() == spectralContext.secondary.size());
    REQUIRE_FALSE(timeContext.secondary.empty());
    REQUIRE(timeContext.secondary != spectralContext.secondary);
    REQUIRE(timeContext.primary != spectralContext.primary);
}

TEST_CASE("Graph preview executor renders preview nodes after non-preview processors", "[cycle-v2][runtime]") {
    NodeGraph graph;
    graph.addNode(previewNode(
            "source",
            NodeKind::GenericProcessor,
            {},
            { { "out", "Out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo, PortPurpose::Signal, false } }));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Reverb, "reverb", { 220.f, 0.f }));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Waveshaper, "waveshaper", { 440.f, 0.f }));
    graph.addEdge({ "source", "out", "reverb", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    graph.addEdge({ "reverb", "time", "waveshaper", "time", PortDomain::TimeSignal, ConnectionKind::Signal });

    const auto compileResult = GraphCompiler().compile(graph);
    REQUIRE(compileResult.succeeded());

    const auto result = GraphPreviewExecutor().render(compileResult.plan, 4);

    REQUIRE(findPreview(result, "waveshaper").secondary.size() == 4);
    REQUIRE(findPreview(result, "waveshaper").secondary[0] == Catch::Approx(0.f));
    REQUIRE(findPreview(result, "waveshaper").secondary[3] == Catch::Approx(1.f));
}
