#include <algorithm>

#include "Graph/TrimeshSignalSemantics.h"

#include "Graph/GraphEdgeIndex.h"

#include "Graph/NodeParameterMap.h"

namespace CycleV2 {

const Node* TrimeshSignalSemantics::sourceThroughPan(
        const NodeGraph& graph,
        const String& nodeId,
        const GraphEdgeIndex* edgeIndex) {
    String currentId = nodeId;
    StringArray visited;
    while (currentId.isNotEmpty() && !visited.contains(currentId)) {
        visited.add(currentId);
        const Node* node = graph.findNode(currentId);
        if (node == nullptr) {
            return nullptr;
        }
        if (node->kind == NodeKind::TrilinearMesh) {
            return node;
        }
        if (node->kind != NodeKind::SpectralLayer) {
            return nullptr;
        }

        const Edge* input = nullptr;
        if (edgeIndex != nullptr) {
            for (const size_t candidate : edgeIndex->edgesToInput(currentId, "in")) {
                const Edge& edge = graph.getEdges()[candidate];
                if (!edge.isAttachment()) {
                    input = &edge;
                    break;
                }
            }
        } else {
            const auto found = std::find_if(
                    graph.getEdges().begin(),
                    graph.getEdges().end(),
                    [&](const Edge& edge) {
                        return !edge.isAttachment()
                                && edge.destNodeId == currentId
                                && edge.destPortId == "in";
                    });
            if (found != graph.getEdges().end()) {
                input = &*found;
            }
        }
        if (input == nullptr) {
            return nullptr;
        }
        currentId = input->sourceNodeId;
    }

    return nullptr;
}

PortDomain TrimeshSignalSemantics::domain(const Node& node) {
    const String signalType = parameterValueForNode(node, "signalType", "time");
    if (signalType == "spectralMagnitude") {
        return PortDomain::SpectralMagnitudeSignal;
    }
    if (signalType == "spectralPhase") {
        return PortDomain::SpectralPhaseSignal;
    }
    return PortDomain::TimeSignal;
}

bool TrimeshSignalSemantics::isBipolar(const Node& node) {
    return isBipolar(node.parameters);
}

bool TrimeshSignalSemantics::isBipolar(
        const std::vector<NodeParameter>& parameters) {
    const NodeParameterMap parameterMap(parameters);
    const String signalType = parameterMap.stringValue("signalType", "time");
    if (signalType != "spectralMagnitude") {
        return true;
    }
    return parameterMap.stringValue("polarity", "unipolar") == "bipolar";
}

}
