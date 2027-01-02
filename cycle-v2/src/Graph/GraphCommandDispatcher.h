#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>

#include "Graph/GraphDocument.h"
#include "Graph/PreviewMorphTarget.h"

namespace CycleV2 {

struct TrimeshAuthoringEdits;
struct EnvelopeAuthoringEdits;
struct MeshTopologyEdits;

struct CurveNodeStatePublication {
    juce::String nodeId;
    // Captured once from GraphDocument::graph() when the gesture begins.
    uint64_t durableBaseRevision {};
    NodeModelStatePtr model;
    std::vector<NodeParameter> controls;
};

struct GuideCurveStatePublication {
    juce::String guideId;
    // Captured once from GraphDocument::graph() when the gesture begins.
    uint64_t durableBaseRevision {};
    NodeModelStatePtr model;
    std::vector<NodeParameter> controls;
};

class GraphCommandDispatcher {
public:
    explicit GraphCommandDispatcher(GraphDocument& documentToUse) : document(documentToUse) {}

    GraphEditResult addNode(NodeKind kind, juce::Point<float> position);
    bool setWaveformColourStyle(const juce::String& styleId);
    bool setTimeSurfaceStyle(const juce::String& styleId);
    bool setBipolarSpectralSurfaceStyle(const juce::String& styleId);
    bool setPresetSequence(PresetMidiSequence sequence);
    bool setAuditionNote(int midiNote);
    bool setPresetPatternId(const juce::String& id);
    void syncSavedPresetPack(const juce::String& pack);
    bool setPresetTags(juce::StringArray tags);
    bool setPresetTitle(const juce::String& title);
    GraphEditResult setNodeRationale(const juce::String& nodeId, const juce::String& text);
    GraphEditResult setPresetDescription(const juce::String& text);
    GraphEditResult setExplanationText(const ExplanationTarget& target, const juce::String& text);
    GraphEditResult setGroupInformationCard(const juce::String& groupId,
            std::optional<juce::Point<float>> offset);
    GraphEditResult removeNode(const juce::String& nodeId);
    GraphEditResult removeEdgeAt(size_t edgeIndex);
    GraphEditResult removeCable(const std::vector<size_t>& edgeIndices);
    GraphEditResult connect(const PortAddress& first, const PortAddress& second);
    GraphEditResult toggleSignalProbe(size_t edgeIndex, float tapPosition = 0.5f);
    GraphEditResult removeSignalProbe(const juce::String& probeId);
    GraphEditResult moveSignalProbe(
            const juce::String& probeId,
            juce::Point<float> position);
    bool moveDefaultOutputSpy(juce::Point<float> position);
    bool setDefaultOutputSpyVisible(bool visible);
    bool setDefaultOutputSpyFrequencyView(bool frequencyView);
    bool setDefaultOutputSpyView(PresetPreviewView view);
    GraphEditResult setSignalProbeView(const juce::String& probeId, PresetPreviewView view);
    bool setSpyNoteOffTime(const juce::String& probeId, double noteOffTime);
    bool pinComparisonSpy(const juce::String& probeId);
    bool unpinComparisonSpy(const juce::String& probeId);
    GraphEditResult setSignalProbeFrequencyView(
            const juce::String& probeId, bool frequencyView);
    GraphEditResult reattachSignalProbe(
            const juce::String& probeId,
            size_t edgeIndex,
            float tapPosition);
    GraphEditResult spliceNodeIntoEdge(size_t edgeIndex, const juce::String& nodeId);
    GraphEditResult createGuideCurve();
    GraphEditResult duplicateGuideCurve(const juce::String& guideId);
    GraphEditResult reorderGuideCurve(const juce::String& guideId, int shelfOrder);
    GraphEditResult assignGuideCurve(
            const juce::String& guideId,
            const juce::String& meshNodeId,
            int vertexIndex,
            const juce::String& parameterField);
    GraphEditResult detachGuideCurve(
            const juce::String& meshNodeId,
            int vertexIndex,
            const juce::String& parameterField);
    GraphEditResult convertPhaseBend(const juce::String& nodeId, int vertexIndex);
    GraphEditResult createAndAssignGuideCurve(
            const juce::String& meshNodeId,
            int vertexIndex,
            const juce::String& parameterField);
    GraphEditResult removeGuideCurve(const juce::String& guideId);
    GraphEditResult renameGuideCurve(
            const juce::String& guideId,
            const juce::String& name);
    GraphEditResult publishGuideCurveState(const GuideCurveStatePublication& publication);
    GraphEditResult editGuideCurve(const GuideCurveEdits& edits);
    GraphEditResult editTrimesh(const TrimeshAuthoringEdits& edits);
    GraphEditResult editEnvelope(const EnvelopeAuthoringEdits& edits);
    GraphEditResult editMeshTopology(const MeshTopologyEdits& edits);
    GraphEditResult setGuideHeatmap(
            const juce::String& guideId,
            uint64_t expectedRevision,
            GuideHeatmapAssetPtr asset);
    GraphEditResult clearGuideHeatmap(
            const juce::String& guideId,
            uint64_t expectedRevision);
    GraphEditResult setMeshDimensions(const String& nodeId, int count);
    GraphEditResult setNodeParameter(
            const juce::String& nodeId,
            const juce::String& parameterId,
            const juce::String& label,
            const juce::String& value);
    GraphEditResult applyNodeEdits(const NodeAuthoringEdits& edits);
    GraphEditResult publishCurveState(const CurveNodeStatePublication& publication);
    GraphEditResult setPreviewMorph(float red, float blue);
    GraphEditResult setMappedPreviewMorph(
            const std::vector<PreviewMorphTarget>& targets,
            float keyScale,
            float modWheel);
    GraphEditResult setMappedPreviewMorph(
            const std::vector<PreviewMorphTarget>& targets,
            float keyScale,
            const std::array<float, 128>& controllerValues);
    // During a gesture, expectedRevision is the captured durable model revision.
    GraphEditResult replaceNodeModel(
            const juce::String& nodeId,
            uint64_t expectedRevision,
            NodeModelStatePtr model);
    GraphEditResult setNodeEditorState(const juce::String& nodeId, juce::var editorState);
    GraphEditResult setNodeAudioResource(NodeAudioResourceEdit edit);
    GraphEditResult removeNodeAudioResource(const juce::String& nodeId);
    GraphEditResult moveNode(const juce::String& nodeId, juce::Point<float> position);
    GraphEditResult resizeNode(const juce::String& nodeId, juce::Rectangle<float> bounds);
    GraphEditResult editNodePresentation(
            const juce::String& nodeId,
            const std::function<void(Node&)>& edit);
    GraphEditResult translateNodes(
            const std::vector<juce::String>& nodeIds,
            juce::Point<float> offset);
    GraphEditResult groupNodes(
            const std::vector<juce::String>& nodeIds,
            const juce::String& title = "Group");
    GraphEditResult setNodeGroupCollapsed(const juce::String& groupId, bool collapsed);
    GraphEditResult renameNodeGroup(const juce::String& groupId, const juce::String& title);
    GraphEditResult ungroupNodes(const juce::String& groupId);
    void beginCompoundEdit();
    bool commitCompoundEdit();
    void cancelCompoundEdit();
    void beginTransientEdit();
    void commitTransientEdit();
    void cancelTransientEdit();

    const NodeGraph& editingGraph() const;
    const GraphChangeSet& transientChanges() const;
    // The caller must settle worker reads before mutating the durable graph.
    std::shared_ptr<const NodeGraph> snapshotTransientEditForWorker() const;
    bool hasTransientEdit() const { return transientEdit.has_value(); }
    bool hasActiveEdit() const { return compoundActive || transientEdit.has_value(); }

private:
    struct TransientEdit {
        NodeGraph graph;
        GraphDeltaBuilder delta;
        GraphChangeSet changes;
        int depth { 1 };
        bool changed {};
    };

    bool setPresentationStyle(juce::String& currentStyleId, const juce::String& styleId);
    GraphEditResult apply(const std::function<GraphEditResult(NodeGraph&)>& command);
    GraphEditResult applyIncremental(
            const std::function<void(GraphDeltaBuilder&, const NodeGraph&)>& capture,
            const std::function<GraphEditResult(NodeGraph&)>& command);
    GraphEditResult setNodeBounds(const juce::String& nodeId, juce::Rectangle<float> bounds);
    bool setTrimeshPreviewMorph(
            const juce::String& nodeId,
            const juce::String& red,
            const juce::String& blue,
            bool& changed);
    bool setEnvelopePreviewMorph(
            const Node& node,
            const juce::String& red,
            const juce::String& blue,
            bool& changed);
    void accumulateCompoundChange(const GraphChangeSet& change);
    static void accumulateChange(GraphChangeSet& destination, const GraphChangeSet& change);

    GraphDocument& document;
    std::optional<NodeGraph> compoundBefore;
    GraphDeltaBuilder compoundDelta;
    GraphChangeSet compoundChanges;
    bool compoundActive {};
    bool compoundChanged {};
    int compoundDepth {};
    uint64_t compoundGraphRevision {};
    std::optional<TransientEdit> transientEdit;
};

}
