#include <algorithm>
#include <App/AppConstants.h>

#include "Runtime/GraphPresentationModel.h"
#include "Graph/DefaultOutputProbeResolver.h"
#include "Runtime/GraphPresentationFacts.h"
#include "Runtime/PreviewMorphBinding.h"
#include "Graph/MeshDimensionality.h"
#include "Runtime/PreviewPitchResolver.h"
#include "Runtime/ReverbLocalPreview.h"

#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Control/ModulationTriple.h"

namespace CycleV2 {

namespace {

std::array<std::vector<String>, 128> controllerPreviewRoots(
        const GraphExecutionPlan& plan) {
    std::array<std::vector<String>, 128> roots;
    const auto appendRoot = [&](const String& nodeId,
            const ModulationSourceConfiguration& configuration) {
        const auto controller = ModulationSource::controllerFor(configuration);
        if (!controller.has_value()) {
            return;
        }
        auto& nodes = roots[(size_t) *controller];
        if (std::find(nodes.begin(), nodes.end(), nodeId) == nodes.end()) {
            nodes.push_back(nodeId);
        }
    };
    for (const auto& step : plan.steps) {
        if (const auto source = std::dynamic_pointer_cast<
                    const ModulationSourceConfiguration>(step.configuration.value)) {
            appendRoot(step.nodeId, *source);
            continue;
        }
        const auto triple = std::dynamic_pointer_cast<
                const ModulationTripleConfiguration>(step.configuration.value);
        if (triple != nullptr) {
            for (const auto& source : triple->sources) {
                appendRoot(step.nodeId, source);
            }
        }
    }
    // Compiled inputs exclude inactive and overridden defaults. Inherited
    // Envelope controls must invalidate their consumer, not the Voice Context.
    for (const auto& step : plan.steps) {
        for (const auto& input : step.inputs) {
            if (!isPositiveAndBelow(input.sourceBufferIndex, (int) plan.buffers.size())) {
                continue;
            }
            const auto& buffer = plan.buffers[(size_t) input.sourceBufferIndex];
            const int axis = (int) buffer.defaultModulationSlot - 1;
            const auto triple = std::dynamic_pointer_cast<
                    const ModulationTripleConfiguration>(buffer.defaultModulation);
            if (triple != nullptr && isPositiveAndBelow(axis, (int) triple->sources.size())) {
                appendRoot(step.nodeId,
                        triple->source((size_t) axis, buffer.envelopeModulationProfile));
            }
        }
    }
    return roots;
}

}

GraphPresentationModel::~GraphPresentationModel() {
    scheduler.shutdown();
}

int GraphPresentationModel::auditionMidiNoteForProbe(
        const NodeGraph& graph,
        const String& probeId,
        int fallbackMidiNote) {
    return PreviewPitchResolver::forProbe(graph, probeId, fallbackMidiNote);
}

bool GraphPresentationModel::refresh(
        const NodeGraph& graph,
        uint64_t documentRevision,
        const GraphChangeSet& change) {
    using Performance = GraphPresentationPerformanceMetrics;
    const uint64_t startedAt = performance.timestamp();
    performance.record(Performance::Outcome::Requested);
    requestedGraphRevision = documentRevision;
    const bool compile = current.graphRevision == 0 || requiresCompilation(change);
    const bool preview = compile || requiresPreview(change);
    const uint64_t cancellationStartedAt = performance.timestamp();
    scheduler.cancelAndWait();
    performance.record(
            Performance::Stage::CancellationWait,
            performance.timestamp() - cancellationStartedAt);

    GraphPresentationSnapshot next = current;
    next.graphRevision = documentRevision;
    if (!hasExplicitPreviewMidiNote) {
        next.previewMidiNote = PreviewPitchResolver::forGraph(graph);
    }
    if (compile) {
        const uint64_t compilationStartedAt = performance.timestamp();
        next.compileResult = compiler.compile(graph);
        performance.record(
                Performance::Stage::Compilation,
                performance.timestamp() - compilationStartedAt);
        next.runtimeTrace = {};
        ++compilations;
        if (next.compileResult.succeeded()) {
            const uint64_t runtimeStartedAt = performance.timestamp();
            next.runtimeTrace = GraphRuntime().process(graph, next.compileResult.plan);
            performance.record(
                    Performance::Stage::RuntimeTrace,
                    performance.timestamp() - runtimeStartedAt);
        }
        scheduler.resetAfterCompilation();
        previewRenderer.resetExecutionState();
    } else if (change.guidesChanged
            || hasImpact(change.parameterImpacts, ParameterImpact::DspConfiguration)) {
        refreshConfigurations(graph, next.compileResult.plan, change.nodeIds);
    }
    if (!compile && change.probesChanged) {
        compiler.refreshSignalProbes(graph, next.compileResult.plan);
    }

    bool previewRendered {};
    const auto request = scheduler.request(
            graph,
            next.compileResult.plan,
            documentRevision,
            change,
            { current.graphRevision, current.previewMidiNote,
                    current.previewControllerValues, current.outputSpyView },
            compile,
            preview,
            PresentationRefreshScope::Downstream);
    if (!compile && !request.edit.isValid()) {
        performance.record(
                Performance::Stage::SynchronousRefresh,
                performance.timestamp() - startedAt);
        performance.record(Performance::Outcome::NoWork);
        return true;
    }
    scheduler.executeSynchronous(
            next.compileResult.plan,
            request,
            [&](const auto& products) {
                return previewRenderer.render(
                        graph,
                        next,
                        products,
                        compile,
                        PresentationRefreshScope::Downstream,
                        previewRendered,
                        performance);
            });
    if (previewRendered) {
        ++previewRenders;
    }

    const bool accepted = acceptSnapshot(std::move(next), graph, !compile);
    if (accepted && (compile || affectsAudio(change))) {
        publishConfigurationChange();
    }
    performance.record(
            Performance::Stage::SynchronousRefresh,
            performance.timestamp() - startedAt);
    performance.record(accepted
            ? Performance::Outcome::Published
            : Performance::Outcome::StaleOrCancelled);
    return accepted;
}

bool GraphPresentationModel::acceptSnapshot(GraphPresentationSnapshot snapshotToAccept) {
    if (!canAcceptSnapshot(snapshotToAccept)) {
        return false;
    }

    current = std::move(snapshotToAccept);
    ++presentationRevision;
    return true;
}

bool GraphPresentationModel::canAcceptSnapshot(
        const GraphPresentationSnapshot& snapshotToAccept) const {
    return snapshotToAccept.graphRevision == requestedGraphRevision
            && snapshotToAccept.graphRevision >= current.graphRevision;
}

bool GraphPresentationModel::acceptSnapshot(
        GraphPresentationSnapshot snapshotToAccept,
        const NodeGraph& graph,
        bool reuseStructure) {
    if (!canAcceptSnapshot(snapshotToAccept)) {
        return false;
    }
    const GraphPresentationFacts* previous = reuseStructure
            ? snapshotToAccept.facts.get()
            : nullptr;
    const uint64_t factsStartedAt = performance.timestamp();
    snapshotToAccept.facts = std::make_shared<const GraphPresentationFacts>(
            graph, snapshotToAccept, previous);
    performance.record(
            GraphPresentationPerformanceMetrics::Stage::SnapshotFacts,
            performance.timestamp() - factsStartedAt);
    current = std::move(snapshotToAccept);
    ++presentationRevision;
    return true;
}

bool GraphPresentationModel::refreshPreviewMidiNote(
        const NodeGraph& graph,
        uint64_t documentRevision,
        int midiNote,
        const std::vector<String>& changedMorphNodes) {
    const int selectedNote = jlimit(0, 127, midiNote);
    if (current.previewMidiNote == selectedNote) {
        return true;
    }

    scheduler.cancelAndWait();
    if (!changedMorphNodes.empty()) {
        refreshConfigurations(graph, current.compileResult.plan, changedMorphNodes);
    }
    current.previewMidiNote = selectedNote;
    hasExplicitPreviewMidiNote = true;

    std::vector<String> roots;
    roots.reserve(graph.getNodes().size());
    for (const auto& node : graph.getNodes()) {
        roots.push_back(node.id);
    }
    const bool refreshed = refreshPreviewControls(graph, documentRevision, std::move(roots));
    if (refreshed && !changedMorphNodes.empty()) {
        publishConfigurationChange();
    }
    return refreshed;
}

bool GraphPresentationModel::refreshPreviewModWheelValue(
        const NodeGraph& graph,
        uint64_t documentRevision,
        int value) {
    return refreshPreviewControllerValue(graph, documentRevision, 1, value);
}

bool GraphPresentationModel::refreshPreviewControllerValue(
        const NodeGraph& graph,
        uint64_t documentRevision,
        int controller,
        int value) {
    auto values = current.previewControllerValues;
    values[(size_t) jlimit(0, 127, controller)] = jlimit(0, 127, value);
    return refreshPreviewControllerValues(graph, documentRevision, values);
}

bool GraphPresentationModel::refreshPreviewControllerValues(
        const NodeGraph& graph,
        uint64_t documentRevision,
        const std::array<int, 128>& values) {
    if (std::any_of(values.begin(), values.end(), [](int value) { return value < 0 || value > 127; })) {
        return false;
    }
    if (current.previewControllerValues == values) {
        return true;
    }

    scheduler.cancelAndWait();
    std::vector<String> roots;
    for (size_t controller = 0; controller < values.size(); ++controller) {
        if (current.previewControllerValues[controller] == values[controller]) {
            continue;
        }
        for (const auto& root : controllerPreviewRootNodeIds[controller]) {
            if (std::find(roots.begin(), roots.end(), root) == roots.end()) {
                roots.push_back(root);
            }
        }
    }
    current.previewControllerValues = values;
    return refreshPreviewControls(graph, documentRevision, std::move(roots));
}

void GraphPresentationModel::stagePreviewModWheelValue(int value) {
    stagePreviewControllerValue(1, value);
}

std::optional<MorphPosition> GraphPresentationModel::previewMorphForNode(const Node& node) const {
    if (!nodeMorphTargets.contains(node.id)) {
        return std::nullopt;
    }
    const auto dimensions = MeshDimensionality::dimensions(node);
    MorphPosition position = MeshDimensionality::position(node);
    for (const auto& target : nodeMorphTargets[node.id]) {
        const int axis = MeshDimensionality::axisForPort(target.parameterId);
        if (axis < 0 || !dimensions.active(axis)) {
            continue;
        }
        const float value = target.control == PreviewMorphControl::KeyScale
                ? ModulationSource::normalizeKey(current.previewMidiNote,
                        Constants::LowestMidiNote, Constants::HighestMidiNote)
                : (float) previewControllerValue(target.controller) / 127.f;
        position[axis].setValueDirect(value);
    }
    return position;
}

void GraphPresentationModel::stagePreviewControllerValue(int controller, int value) {
    current.previewControllerValues[(size_t) jlimit(0, 127, controller)]
            = jlimit(0, 127, value);
}

GraphChangeSet GraphPresentationModel::modWheelPreviewChange(
        GraphChangeSet change) const {
    return controllerPreviewChange(std::move(change), 1);
}

GraphChangeSet GraphPresentationModel::controllerPreviewChange(
        GraphChangeSet change, int controller) const {
    change.parameterImpacts = change.parameterImpacts | ParameterImpact::Preview;
    for (const auto& nodeId : controllerPreviewRootNodeIds[
            (size_t) jlimit(0, 127, controller)]) {
        if (std::find(change.nodeIds.begin(), change.nodeIds.end(), nodeId)
                == change.nodeIds.end()) {
            change.nodeIds.push_back(nodeId);
        }
    }
    return change;
}

bool GraphPresentationModel::refreshPreviewControls(
        const NodeGraph& graph,
        uint64_t documentRevision,
        std::vector<String> rootNodeIds) {
    if (rootNodeIds.empty()) {
        return true;
    }

    GraphChangeSet change;
    change.parameterImpacts = ParameterImpact::Preview;
    change.nodeIds = std::move(rootNodeIds);
    return refresh(graph, documentRevision, change);
}

void GraphPresentationModel::refreshAsync(
        NodeGraph graph,
        uint64_t documentRevision,
        GraphChangeSet change,
        PresentationRefreshScope scope,
        std::function<void()> completion) {
    refreshAsync(
            std::make_shared<const NodeGraph>(std::move(graph)),
            documentRevision,
            std::move(change),
            scope,
            std::move(completion));
}

void GraphPresentationModel::cancelPendingRefreshes() {
    scheduler.cancelAndWait();
}

void GraphPresentationModel::refreshAsync(
        std::shared_ptr<const NodeGraph> graph,
        uint64_t documentRevision,
        GraphChangeSet change,
        PresentationRefreshScope scope,
        std::function<void()> completion) {
    using Performance = GraphPresentationPerformanceMetrics;
    const uint64_t requestedAt = performance.timestamp();
    if (graph == nullptr) {
        return;
    }
    if (current.graphRevision == 0 || requiresCompilation(change)) {
        refresh(*graph, documentRevision, change);
        performance.record(
                Performance::Stage::EndToEnd,
                performance.timestamp() - requestedAt);
        if (completion) {
            completion();
        }
        return;
    }
    performance.record(Performance::Outcome::Requested);

    requestedGraphRevision = documentRevision;
    const uint64_t generation = scheduler.beginAsyncRequest();
    const bool preview = requiresPreview(change);
    GraphPresentationSnapshot next = current;
    next.graphRevision = documentRevision;
    const auto request = scheduler.request(
            *graph,
            next.compileResult.plan,
            documentRevision,
            change,
            { current.graphRevision, current.previewMidiNote,
                    current.previewControllerValues, current.outputSpyView },
            false,
            preview,
            scope);
    if (!request.edit.isValid() || request.invalidations.empty()) {
        acceptSnapshot(std::move(next), *graph, true);
        performance.record(
                Performance::Stage::EndToEnd,
                performance.timestamp() - requestedAt);
        performance.record(Performance::Outcome::NoWork);
        if (completion) {
            completion();
        }
        return;
    }

    AsyncRefresh refresh;
    refresh.graph = std::move(graph);
    refresh.change = std::move(change);
    refresh.scope = scope;
    refresh.request = request;
    refresh.snapshot = std::move(next);
    refresh.completion = std::move(completion);
    refresh.requestedAtMicroseconds = requestedAt;
    scheduler.enqueue(
            generation,
            std::move(refresh),
            performance,
            [this](AsyncRefresh& job, const auto& products) {
                return executeAsyncProducts(job, products);
            },
            [this](AsyncRefresh& job) {
                if (!acceptSnapshot(std::move(job.snapshot), *job.graph, true)) {
                    return false;
                }
                if (job.scope == PresentationRefreshScope::Downstream
                        && (job.change.guidesChanged
                                || hasImpact(job.change.parameterImpacts,
                                        ParameterImpact::DspConfiguration))) {
                    publishConfigurationChange();
                }
                if (job.previewRendered) {
                    ++previewRenders;
                }
                return true;
            });
}

bool GraphPresentationModel::executeAsyncProducts(
        AsyncRefresh& refresh,
        const std::vector<PlannedNodeProduct>& products) {
    auto& next = refresh.snapshot;
    const bool preparesConfiguration = std::any_of(
            products.begin(), products.end(), [](const auto& product) {
                return product.product == UpdateProduct::AudioConfiguration;
            });
    if (preparesConfiguration
            || (refresh.scope != PresentationRefreshScope::Downstream
                    && hasImpact(refresh.change.parameterImpacts,
                            ParameterImpact::DspConfiguration))) {
        refreshConfigurations(*refresh.graph, next.compileResult.plan, refresh.change.nodeIds);
    }
    if (!scheduler.isCurrent(refresh) || !requiresPreview(refresh.change)
            || !next.compileResult.succeeded()) {
        return scheduler.isCurrent(refresh);
    }

    return previewRenderer.render(
            *refresh.graph,
            next,
            products,
            false,
            refresh.scope,
            refresh.previewRendered,
            performance,
            [&] { return scheduler.isCurrent(refresh); });
}

bool GraphPresentationModel::refreshLocalNodePreview(
        const Node& node,
        std::function<void()> completion) {
    const auto& plan = current.compileResult.plan;
    const auto found = plan.dependencyIndex.stepIndexById.find(node.id);
    if (found == plan.dependencyIndex.stepIndexById.end()) {
        return false;
    }
    const size_t stepIndex = static_cast<size_t>(found->second);
    auto input = ReverbLocalPreview::prepare(node, plan.steps[stepIndex]);
    if (!input.has_value()) {
        return false;
    }

    auto preview = std::make_shared<NodePreviewResult>();
    scheduler.enqueueLocalProduct(
            performance,
            [input = std::move(input), preview] {
                *preview = ReverbLocalPreview::render(*input);
            },
            [this, stepIndex, preview, completion = std::move(completion)] {
                GraphPreviewExecutor::publishLocalNodePreview(
                        current.previewResult, stepIndex, std::move(*preview));
                scheduler.invalidateLocalPreview(
                        current.compileResult.plan,
                        current.compileResult.plan.steps[stepIndex].nodeId);
                ++previewRenders;
                ++presentationRevision;
                if (completion) {
                    completion();
                }
            });
    return true;
}

void GraphPresentationModel::recordEditorMovement(
        const String& nodeId,
        const String& field,
        uint64_t effectiveFingerprint,
        bool deferredUntilCommit) {
    scheduler.recordEditorMovement(
            current.compileResult.plan,
            nodeId,
            field,
            effectiveFingerprint,
            deferredUntilCommit);
}

void GraphPresentationModel::commitLocalEditorState(
        const String& nodeId,
        const String& field,
        uint64_t effectiveFingerprint,
        uint64_t documentRevision) {
    if (!scheduler.commitLocalEditorState(
                current.compileResult.plan,
                nodeId,
                field,
                effectiveFingerprint)) {
        return;
    }
    requestedGraphRevision = documentRevision;
    GraphPresentationSnapshot next = current;
    next.graphRevision = documentRevision;
    acceptSnapshot(std::move(next));
}

GraphAudioResult GraphPresentationModel::captureAudio(
        const NodeGraph& graph,
        size_t frameCount) const {
    if (!current.compileResult.succeeded()) {
        return {};
    }

    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    GraphAudioExecutor captureExecutor;
    captureExecutor.prepareExecution(current.compileResult.plan, spec);
    return captureExecutor.process(graph, current.compileResult.plan, frameCount);
}

std::optional<GraphPreviewResult::SignalProbePreview>
GraphPresentationModel::captureProbePreview(
        const NodeGraph& graph,
        const String& probeId,
        size_t rasterRowCount,
        int midiNote,
        double noteOffTime,
        std::optional<PresetPreviewView> viewOverride) {
    if (!current.compileResult.succeeded() || rasterRowCount == 0) {
        return std::nullopt;
    }
    const auto* probe = graph.findSignalProbe(probeId);
    const auto view = probeId == DefaultOutputProbeResolver::probeId
            ? current.outputSpyView : probe != nullptr ? probe->view : PresetPreviewView::Time;
    return previewRenderer.captureProbePreview(
            graph,
            current,
            probeId,
            rasterRowCount,
            midiNote,
            performance,
            noteOffTime,
            viewOverride.value_or(view));
}

std::vector<std::optional<GraphPreviewResult::SignalProbePreview>>
GraphPresentationModel::captureProbePreviews(
        const NodeGraph& graph,
        const std::vector<String>& probeIds,
        size_t rasterRowCount,
        int midiNote) {
    if (!current.compileResult.succeeded() || rasterRowCount == 0) {
        return std::vector<std::optional<GraphPreviewResult::SignalProbePreview>>(
                probeIds.size());
    }
    return previewRenderer.captureProbePreviews(
            graph, current, probeIds, rasterRowCount,
            midiNote, performance, current.outputSpyView);
}

double GraphPresentationModel::probeNoteOffTime(const String& probeId) const {
    const auto found = current.probeNoteOffTimes.find(probeId);
    return found != current.probeNoteOffTimes.end() ? found->second : 1.;
}

void GraphPresentationModel::commitProbePreview(GraphPreviewResult::SignalProbePreview preview) {
    scheduler.cancelAndWait();
    if (preview.noteOffTime < 1.) {
        current.probeNoteOffTimes[preview.probeId] = preview.noteOffTime;
    } else {
        current.probeNoteOffTimes.erase(preview.probeId);
    }
    PresentationPreviewRenderer::publishProbePreview(current, std::move(preview));
    ++presentationRevision;
}

bool GraphPresentationModel::prepareProbeCaptureForNode(
        const NodeGraph& graph,
        const String& nodeId) {
    auto& plan = current.compileResult.plan;
    const auto found = plan.dependencyIndex.stepIndexById.find(nodeId);
    const Node* node = graph.findNode(nodeId);
    if (!current.compileResult.succeeded() || found == plan.dependencyIndex.stepIndexById.end()
            || !isPositiveAndBelow(found->second, (int) plan.steps.size())
            || node == nullptr) {
        return false;
    }
    auto& step = plan.steps[(size_t) found->second];
    if (step.kind != NodeKind::TrilinearMesh || node->model != step.model) {
        return false;
    }
    auto configuration = configurationFactory.refreshTrimeshParameters(
            node->parameters, step.configuration.value.get());
    if (configuration == nullptr) {
        return false;
    }
    step.parameters = node->parameters;
    step.configuration.value = std::move(configuration);
    ++step.configuration.revision;
    current.waveformCaptures = std::make_shared<SignalProbeWaveformCapture>();
    return true;
}

bool GraphPresentationModel::affectsAudio(const GraphChangeSet& change) {
    return requiresCompilation(change)
            || change.guidesChanged
            || hasImpact(change.parameterImpacts, ParameterImpact::DspConfiguration);
}

bool GraphPresentationModel::requiresCompilation(const GraphChangeSet& change) {
    return change.topologyChanged
            || hasImpact(change.parameterImpacts, ParameterImpact::GraphSemantics);
}

bool GraphPresentationModel::requiresPreview(const GraphChangeSet& change) const {
    return change.probesChanged
            || change.guidesChanged
            || hasImpact(change.parameterImpacts, ParameterImpact::DspConfiguration)
            || hasImpact(change.parameterImpacts, ParameterImpact::Preview)
            || hasImpact(change.parameterImpacts, ParameterImpact::Presentation);
}

void GraphPresentationModel::publishConfigurationChange() {
    controllerPreviewRootNodeIds = controllerPreviewRoots(current.compileResult.plan);
    refreshPreviewMorphBindings();
    ++audioRevision;
}

void GraphPresentationModel::refreshPreviewMorphBindings() {
    const auto targets = PreviewMorphBinding::fromPlan(current.compileResult.plan);
    keyScaleTargets.clear();
    nodeMorphTargets.clear();
    for (auto& targets : controllerTargets) {
        targets.clear();
    }
    for (const auto& target : targets) {
        nodeMorphTargets.getReference(target.nodeId).push_back(target);
        if (target.control == PreviewMorphControl::KeyScale) {
            keyScaleTargets.push_back(target);
        } else {
            controllerTargets[(size_t) jlimit(0, 127, target.controller)]
                    .push_back(target);
        }
    }
}

void GraphPresentationModel::refreshConfigurations(
        const NodeGraph& graph,
        GraphExecutionPlan& plan,
        const std::vector<String>& nodeIds) {
    const uint64_t startedAt = performance.timestamp();
    compiler.refreshVoiceContexts(graph, plan);
    for (auto& step : plan.steps) {
        const bool directlyChanged = nodeIds.empty()
                || std::find(nodeIds.begin(), nodeIds.end(), step.nodeId) != nodeIds.end();
        if (!directlyChanged) {
            continue;
        }
        refreshConfigurationForStep(graph, step);
    }
    performance.record(GraphPresentationPerformanceMetrics::Stage::Configuration,
            performance.timestamp() - startedAt);
}

void GraphPresentationModel::refreshConfigurationForStep(
        const NodeGraph& graph,
        GraphExecutionStep& step) {
    const Node* node = graph.findNode(step.nodeId);
    if (node == nullptr) {
        return;
    }
    step.parameters = node->parameters;
    const AudioExecutionSpec spec;
    const String key = configurationFactory.keyFor(
            step.audioRole,
            step.parameters,
            node->model,
            spec,
            &graph,
            step.nodeId,
            effectiveScratchSourceNodeId(step));
    if (step.configuration.key == key) {
        return;
    }
    auto value = configurationFactory.create(
            step.audioRole,
            step.parameters,
            node->model,
            spec,
            &graph,
            step.nodeId,
            effectiveScratchSourceNodeId(step),
            step.configuration.value.get());
    if (value != nullptr) {
        step.configuration = {
                step.configuration.revision + 1,
                key,
                std::move(value)
        };
    }
}

}
