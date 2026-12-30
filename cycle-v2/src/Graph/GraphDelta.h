#pragma once

#include <cstddef>
#include <optional>
#include <variant>

#include "Graph/GraphEditTypes.h"

namespace CycleV2 {

struct CableDeletionPlan;

struct NodeParameterDelta {
    juce::String nodeId;
    juce::String parameterId;
    std::optional<NodeParameter> before;
    std::optional<NodeParameter> after;
};

struct NodeModelDelta {
    juce::String nodeId;
    NodeModelStatePtr before;
    NodeModelStatePtr after;
};

struct NodeEditorStateDelta {
    juce::String nodeId;
    juce::var before;
    juce::var after;
};

struct NodeBoundsDelta {
    juce::String nodeId;
    juce::Rectangle<float> before;
    juce::Rectangle<float> after;
};

struct NodeGroupDelta {
    juce::String groupId;
    std::optional<NodeGroup> before;
    std::optional<NodeGroup> after;
    size_t beforeIndex {};
};

struct SignalProbePositionDelta {
    juce::String probeId;
    std::optional<juce::Point<float>> before;
    std::optional<juce::Point<float>> after;
};

struct GuideCurveDelta {
    juce::String guideId;
    GuideCurveResource before;
    GuideCurveResource after;
};

struct IndexedNodeState {
    size_t index {};
    Node node;
};

struct IndexedProbeState {
    size_t index {};
    SignalProbe probe;
};

struct CableDeletionDelta {
    std::optional<IndexedNodeState> pan;
    std::vector<IndexedEdgeState> edges;
    std::vector<IndexedProbeState> probes;
};

struct EdgeInputDelta {
    juce::String nodeId;
    juce::String portId;
    std::vector<IndexedEdgeState> before;
};

struct EdgeRoutingDelta {
    std::vector<IndexedEdgeState> before;
    std::vector<IndexedEdgeState> after;
};

using RoutingDelta = std::variant<EdgeRoutingDelta, CableDeletionDelta>;

class GraphDelta {
public:
    void applyForward(NodeGraph& graph) const;
    void applyInverse(NodeGraph& graph) const;

    bool empty() const;
    const GraphChangeSet& change() const { return changes; }

private:
    friend class GraphDeltaBuilder;
    friend struct JournalDelta;

    void apply(NodeGraph& graph, bool forward) const;
    static void applyRouting(NodeGraph& graph, const RoutingDelta& delta, bool forward);
    static void applyCableDeletion(
            NodeGraph& graph,
            const CableDeletionDelta& deletion,
            bool forward);

    std::vector<NodeParameterDelta> parameters;
    std::vector<NodeModelDelta> models;
    std::vector<NodeEditorStateDelta> editorStates;
    std::vector<NodeBoundsDelta> bounds;
    std::vector<NodeGroupDelta> nodeGroups;
    std::vector<SignalProbePositionDelta> probePositions;
    std::vector<GuideCurveDelta> guides;
    std::vector<RoutingDelta> routing;
    GraphChangeSet changes;
};

class GraphDeltaBuilder {
public:
    void captureNodeParameter(
            const NodeGraph& graph,
            const juce::String& nodeId,
            const juce::String& parameterId);
    void captureNodeModel(const NodeGraph& graph, const juce::String& nodeId);
    void captureNodeEditorState(const NodeGraph& graph, const juce::String& nodeId);
    void captureNodeBounds(const NodeGraph& graph, const juce::String& nodeId);
    void captureNodeGroup(const NodeGraph& graph, const juce::String& groupId);
    void captureSignalProbePosition(const NodeGraph& graph, const juce::String& probeId);
    void captureGuideCurve(const NodeGraph& graph, const juce::String& guideId);
    void captureEdgesToInput(
            const NodeGraph& graph,
            const juce::String& nodeId,
            const juce::String& portId);
    void captureCableDeletion(const NodeGraph& graph, const CableDeletionPlan& plan);
    void finishCommand(const NodeGraph& graph, const GraphChangeSet& changes, bool changed);

    GraphDelta finish(const NodeGraph& graph, GraphChangeSet changes) const;
    void restore(NodeGraph& graph, GraphChangeSet changes = {}) const;
    bool empty() const;
    NodeModelStatePtr originalNodeModel(const juce::String& nodeId) const;
    const GuideCurveResource* originalGuideCurve(const juce::String& guideId) const;

private:
    std::vector<NodeParameterDelta> parameters;
    std::vector<NodeModelDelta> models;
    std::vector<NodeEditorStateDelta> editorStates;
    std::vector<NodeBoundsDelta> bounds;
    std::vector<NodeGroupDelta> nodeGroups;
    std::vector<SignalProbePositionDelta> probePositions;
    std::vector<GuideCurveDelta> guides;
    std::vector<EdgeInputDelta> edgeInputs;
    std::vector<CableDeletionDelta> cableDeletions;
    std::vector<RoutingDelta> routing;
};

}
