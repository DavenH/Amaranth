#include <Curve/Mesh/VertCube.h>
#include <Curve/GuideCurveProvider.h>

#include "PhaseBendConversion.h"
#include "GuideCurvePreparation.h"
#include "GuideGraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/MeshDimensionality.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"

namespace CycleV2 {

std::optional<PhaseBendConversion> PhaseBendConversion::source(
        const NodeGraph& graph, const String& nodeId, int vertexIndex) {
    const Node* node = graph.findNode(nodeId);
    if (!node || node->kind != NodeKind::TrilinearMesh || MeshDimensionality::dimensions(*node).axisCount() != 1) {
        return {};
    }
    const auto targets = TrimeshGuideAttachmentTarget::cubeTargetsForVertex(*node, vertexIndex, "phase");
    if (targets.size() != 1 || graph.guideAssignmentForTarget(nodeId, targets.front())) {
        return {};
    }
    const auto& mesh = static_cast<const TrimeshNodeModelState&>(*node->model).mesh();
    const auto* cube = mesh.getCubes()[(size_t) targets.front().cubeIndex];
    const auto& bend = cube->railBend(Vertex::Time);
    if (bend.phase.straight()) {
        return {};
    }
    const auto low = cube->getFace(Vertex::Time, VertCube::LowPole);
    const auto high = cube->getFace(Vertex::Time, VertCube::HighPole);
    const float span = high[0]->values[Vertex::Phase] - low[0]->values[Vertex::Phase];
    for (int i = 0; i < 4; ++i) {
        if (low[i]->values[Vertex::Time] >= high[i]->values[Vertex::Time]
                || std::abs(high[i]->values[Vertex::Phase] - low[i]->values[Vertex::Phase] - span) > 1.e-6f) {
            return {};
        }
    }
    return PhaseBendConversion { targets.front(), span + bend.phaseDepth() };
}

namespace {

NodeModelStatePtr makeGuide(const Amaranth::ControlBend& bend, float span) {
    const auto offset = [&](float t) { return span * ((float) bend.value(t) - t); };
    constexpr float padding = GuideCurvePreparation::padding;
    std::vector<FlatCurveVertex> points;
    for (int i = 0; i <= 32; ++i) {
        const float t = i / 32.f;
        points.push_back({ (CurveVertexId) i + 1, juce::jmap(t, padding, 1.f - padding), 0.5f + offset(t), 1.f });
    }
    FlatCurveModel model("CycleV2GuideCurve");
    if (!model.replaceVertices(std::move(points))) {
        return {};
    }

    // Check the actual prepared guide, including the held sample at each
    // address. Abort before allocating a document resource if it would drift.
    GuideCurveResource guide;
    guide.model = CurveNodeModelState::copyOf(model, 1);
    constexpr int size = GuideCurveProvider::tableSize;
    std::vector<float> scratch(size), table(size);
    if (!GuideCurvePreparation::prepare(guide, nullptr,
            Buffer<float>(scratch.data(), size), Buffer<float>(table.data(), size))) {
        return {};
    }
    constexpr float tolerance = 0.0005f;
    for (int i = 0; i < size; ++i) {
        const float expected = offset((float) i / (size - 1));
        if (!std::isfinite(table[i]) || std::abs(table[i] - expected) > tolerance
                || (i > 0 && std::abs(table[i - 1] - expected) > tolerance)) {
            return {};
        }
    }
    return guide.model;
}

}

GraphEditResult GuideGraphEditor::convertPhaseBend(NodeGraph& graph, const String& nodeId, int vertexIndex) const {
    const auto source = PhaseBendConversion::source(graph, nodeId, vertexIndex);
    if (!source) {
        return { GraphEditCode::ValidationRejected, nodeId, {} };
    }
    const auto& state = static_cast<const TrimeshNodeModelState&>(*graph.findNode(nodeId)->model);
    const size_t index = (size_t) source->target.cubeIndex;
    auto bend = state.mesh().getCubes()[index]->railBend(Vertex::Time);
    const auto model = makeGuide(bend.phase, source->span);
    if (!model) {
        return { GraphEditCode::ValidationRejected, nodeId, {} };
    }

    auto mesh = std::make_unique<Mesh>();
    mesh->deepCopy(&state.mesh());
    auto* cube = mesh->getCubes()[index];
    bend.phase = {};
    bend.phaseLift = false;
    cube->setRailBend(Vertex::Time, bend);
    cube->guideCurveGainAt(Vertex::Phase) = 0.5f;
    const auto revision = state.revision();
    auto next = TrimeshNodeModelState::takeOwnership(std::move(mesh), revision + 1);

    const auto created = createGuideCurve(graph);
    if (!created.succeeded()) {
        return created;
    }
    graph.findGuideCurveForEditing(created.nodeId)->model = model;
    if (!graph.assignGuideCurve({ created.nodeId, nodeId, source->target })) {
        graph.removeGuideCurve(created.nodeId);
        return { GraphEditCode::ValidationRejected, nodeId, {} };
    }
    auto result = GraphNodeStateEditor().replaceNodeModel(graph, nodeId, revision, std::move(next));
    if (!result.succeeded()) {
        graph.removeGuideCurve(created.nodeId);
        return result;
    }
    result.changes.guidesChanged = true;
    result.changes.guidePresentationChanged = true;
    return result;
}

}
