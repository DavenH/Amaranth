#pragma once

#include "Graph/NodeGraph.h"

namespace CycleV2 {

class GraphEdgeIndex;

class TrimeshSignalSemantics {
public:
    static const Node* sourceThroughPan(
            const NodeGraph& graph,
            const String& nodeId,
            const GraphEdgeIndex* edgeIndex = nullptr);
    static PortDomain domain(const Node& node);
    static bool isBipolar(const Node& node);
    static bool isBipolar(const std::vector<NodeParameter>& parameters);
};

}
