#pragma once

#include "UI/NodeCanvasViewport.h"
#include "Graph/GraphEditTypes.h"

#include <optional>
#include <vector>

namespace CycleV2 {

class GraphEdgeIndex;

enum class NodeSceneTargetKind {
    Empty,
    Edge,
    Node,
    InputPort,
    OutputPort,
    NodeAction,
    ParameterControl,
    PaletteItem,
    ExpandedEditor,
    NodeGroupToggle,
    NodeGroupBackground
};

struct NodeSceneTarget {
    NodeSceneTargetKind kind { NodeSceneTargetKind::Empty };
    juce::String semanticId;
    juce::String nodeId;
    juce::String portId;
    juce::String parameterId;
    juce::Rectangle<float> bounds;
    int edgeIndex { -1 };
    int zOrder {};
    bool snapOnly {};

    bool isPort() const {
        return kind == NodeSceneTargetKind::InputPort
                || kind == NodeSceneTargetKind::OutputPort;
    }

    PortAddress portAddress() const {
        return { nodeId, portId, kind == NodeSceneTargetKind::InputPort };
    }
};

struct NodeSceneEdge {
    int edgeIndex { -1 };
    std::vector<int> edgeIndices;
    juce::Point<float> source;
    juce::Point<float> destination;
    juce::Path cablePath;
    juce::Path hitPath;
    bool destinationPortLike { true };
    bool modulationBundle {};
    bool destinationBundleIncludesYellow { true };
    bool sourceEndpointVisible { true };
    bool destinationEndpointVisible { true };
    bool inlinePan {};
    int destinationMorphMask { 7 };
    bool inactive {};
};

struct NodeCanvasSceneSnapshot {
    uint64_t graphRevision {};
    uint64_t documentRevision {};
    uint64_t viewportRevision {};
    uint64_t presentationRevision {};
    std::vector<NodeSceneTarget> targets;
    std::vector<NodeSceneEdge> edges;
};

class NodeCanvasScene {
public:
    const NodeCanvasSceneSnapshot& build(
            const NodeGraph& graph,
            const NodeCanvasViewport& viewport,
            uint64_t presentationRevision = 0,
            uint64_t documentRevision = 0,
            const GraphEdgeIndex* edgeIndex = nullptr);
    const NodeCanvasSceneSnapshot& snapshot() const { return current; }

    static bool snapOnlyInput(const Node& node, const Port& port, const GraphEdgeIndex& edges);
    static juce::Point<float> portWorldCentre(const Node& node, const Port& port);
    static juce::Rectangle<float> presentationWorldBounds(
            const NodeGraph& graph,
            const Node& node,
            const GraphEdgeIndex& edgeIndex);
    static int cableExtraEdgeIndex(
            const NodeGraph& graph,
            int edgeIndex,
            const GraphEdgeIndex& graphEdgeIndex);
    static juce::Path cablePath(
            juce::Point<float> source,
            juce::Point<float> destination,
            PortSide sourceSide,
            PortSide destinationSide,
            float zoom);

private:
    NodeCanvasSceneSnapshot current;
};

class NodeCanvasHitTester {
public:
    std::optional<NodeSceneTarget> hitTest(
            const NodeCanvasSceneSnapshot& scene,
            juce::Point<float> screenPosition) const;
};

}
