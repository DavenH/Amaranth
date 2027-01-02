#pragma once

#include <optional>

#include "Graph/NodeGraph.h"

namespace CycleV2 {

struct PhaseBendConversion {
    TrimeshCubeComponentGuideTarget target;
    float span {};

    static std::optional<PhaseBendConversion> source(const NodeGraph& graph, const String& nodeId, int vertexIndex);
};

}
