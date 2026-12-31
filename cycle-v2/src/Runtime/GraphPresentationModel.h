#pragma once

#include <Obj/MorphPosition.h>

#include <functional>
#include <memory>
#include <optional>

#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/GraphPresentationPerformanceMetrics.h"
#include "Runtime/GraphPresentationSnapshot.h"
#include "Runtime/NodeUpdateGraph.h"
#include "Runtime/PresentationPreviewRenderer.h"
#include "Runtime/PresentationRefreshScheduler.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphEditTypes.h"
#include "Graph/PresetPresentation.h"
#include "Graph/PreviewMorphTarget.h"

namespace CycleV2 {

class GraphPresentationModel {
public:
    GraphPresentationModel() = default;
    ~GraphPresentationModel();

    static bool affectsAudio(const GraphChangeSet& change);
    bool refresh(
            const NodeGraph& graph,
            uint64_t documentRevision,
            const GraphChangeSet& change = {});
    bool acceptSnapshot(GraphPresentationSnapshot snapshot);
    bool refreshPreviewMidiNote(
            const NodeGraph& graph,
            uint64_t documentRevision,
            int midiNote,
            const std::vector<String>& changedMorphNodes = {});
    bool refreshPreviewModWheelValue(
            const NodeGraph& graph,
            uint64_t documentRevision,
            int value);
    bool refreshPreviewControllerValue(
            const NodeGraph& graph,
            uint64_t documentRevision,
            int controller,
            int value);
    bool refreshPreviewControllerValues(
            const NodeGraph& graph,
            uint64_t documentRevision,
            const std::array<int, 128>& values);
    void stagePreviewModWheelValue(int value);
    void stagePreviewControllerValue(int controller, int value);
    GraphChangeSet modWheelPreviewChange(GraphChangeSet change) const;
    GraphChangeSet controllerPreviewChange(GraphChangeSet change, int controller) const;
    void refreshAsync(
            NodeGraph graph,
            uint64_t documentRevision,
            GraphChangeSet change,
            PresentationRefreshScope scope,
            std::function<void()> completion = {});
    void refreshAsync(
            std::shared_ptr<const NodeGraph> graph,
            uint64_t documentRevision,
            GraphChangeSet change,
            PresentationRefreshScope scope,
            std::function<void()> completion = {});
    void cancelPendingRefreshes();
    void recordEditorMovement(
            const String& nodeId,
            const String& field,
            uint64_t effectiveFingerprint,
            bool deferredUntilCommit);
    bool refreshLocalNodePreview(
            const Node& node,
            std::function<void()> completion);
    void commitLocalEditorState(
            const String& nodeId,
            const String& field,
            uint64_t effectiveFingerprint,
            uint64_t documentRevision);

    const GraphPresentationSnapshot& snapshot() const { return current; }
    const GraphCompileResult& compileResult() const { return current.compileResult; }
    const RuntimeProcessTrace& runtimeTrace() const { return current.runtimeTrace; }
    const GraphPreviewResult& previewResult() const { return current.previewResult; }
    int previewMidiNote() const { return current.previewMidiNote; }
    int previewModWheelValue() const { return previewControllerValue(1); }
    int previewControllerValue(int controller) const {
        return current.previewControllerValues[(size_t) jlimit(0, 127, controller)];
    }
    const std::array<int, 128>& previewControllerValues() const {
        return current.previewControllerValues;
    }
    std::optional<MorphPosition> previewMorphForNode(const Node& node) const;
    bool hasModWheelPreviewRoots() const { return hasControllerPreviewRoots(1); }
    bool hasControllerPreviewRoots(int controller) const {
        return !controllerPreviewRootNodeIds[(size_t) jlimit(0, 127, controller)].empty();
    }
    const std::vector<PreviewMorphTarget>& keyScaleMorphTargets() const {
        return keyScaleTargets;
    }
    const std::vector<PreviewMorphTarget>& modWheelMorphTargets() const {
        return controllerMorphTargets(1);
    }
    const std::vector<PreviewMorphTarget>& controllerMorphTargets(int controller) const {
        return controllerTargets[(size_t) jlimit(0, 127, controller)];
    }
    uint64_t revision() const { return presentationRevision; }
    uint64_t audioPlanRevision() const { return audioRevision; }
    size_t compilationCount() const { return compilations; }
    size_t previewRenderCount() const { return previewRenders; }
    size_t previewAudioProcessCount(const String& nodeId) const {
        return previewRenderer.diagnosticProcessCount(nodeId);
    }
    const UpdateAuditTrace& updateTrace() const { return scheduler.trace(); }
    PresentationGestureSession& editSession() { return scheduler.editSession(); }
    juce::var performanceMetrics() const { return performance.toVar(); }
    void resetPerformanceMetrics() { performance.reset(); }

    GraphAudioResult captureAudio(const NodeGraph& graph, size_t frameCount) const;
    static int auditionMidiNoteForProbe(
            const NodeGraph& graph,
            const String& probeId,
            int fallbackMidiNote = 48);
    std::optional<GraphPreviewResult::SignalProbePreview> captureProbePreview(
            const NodeGraph& graph,
            const String& probeId,
            size_t rasterRowCount,
            int midiNote,
            double noteOffTime = 1.,
            std::optional<PresetPreviewView> viewOverride = std::nullopt);
    std::vector<std::optional<GraphPreviewResult::SignalProbePreview>> captureProbePreviews(
            const NodeGraph& graph,
            const std::vector<String>& probeIds,
            size_t rasterRowCount,
            int midiNote);
    double probeNoteOffTime(const String& probeId) const;
    void commitProbePreview(GraphPreviewResult::SignalProbePreview preview);
    void restorePresetControls(const PresetPresentation& preset) {
        current.probeNoteOffTimes = preset.spyNoteOffTimes;
        hasExplicitPreviewMidiNote = preset.auditionNote.has_value();
        if (hasExplicitPreviewMidiNote) {
            current.previewMidiNote = *preset.auditionNote;
        }
    }
    void setProbeNoteOffTimes(const std::map<String, double>& times) {
        current.probeNoteOffTimes = times;
    }
    void setOutputSpyView(PresetPreviewView view) { current.outputSpyView = view; }
    bool prepareProbeCaptureForNode(const NodeGraph& graph, const String& nodeId);
    bool requiresPreview(const GraphChangeSet& change) const;
    static bool requiresCompilation(const GraphChangeSet& change);

private:
    using AsyncRefresh = PresentationRefreshScheduler::AsyncRefresh;

    bool canAcceptSnapshot(const GraphPresentationSnapshot& snapshot) const;
    bool acceptSnapshot(
            GraphPresentationSnapshot snapshot,
            const NodeGraph& graph,
            bool reuseStructure);
    bool refreshPreviewControls(
            const NodeGraph& graph,
            uint64_t documentRevision,
            std::vector<String> rootNodeIds);
    void refreshConfigurations(
            const NodeGraph& graph,
            GraphExecutionPlan& plan,
            const std::vector<String>& nodeIds);
    void refreshConfigurationForStep(
            const NodeGraph& graph,
            GraphExecutionStep& step);
    void refreshPreviewMorphBindings();
    void publishConfigurationChange();
    bool executeAsyncProducts(
            AsyncRefresh& refresh,
            const std::vector<PlannedNodeProduct>& products);

    bool hasExplicitPreviewMidiNote {};

    GraphPresentationSnapshot current;
    GraphCompiler compiler;
    NodeDspConfigurationFactory configurationFactory;
    PresentationRefreshScheduler scheduler;
    PresentationPreviewRenderer previewRenderer;
    uint64_t requestedGraphRevision {};
    uint64_t presentationRevision { 1 };
    uint64_t audioRevision { 1 };
    size_t compilations {};
    size_t previewRenders {};
    std::array<std::vector<String>, 128> controllerPreviewRootNodeIds;
    std::vector<PreviewMorphTarget> keyScaleTargets;
    std::array<std::vector<PreviewMorphTarget>, 128> controllerTargets;
    HashMap<String, std::vector<PreviewMorphTarget>> nodeMorphTargets;
    GraphPresentationPerformanceMetrics performance;
};

}
