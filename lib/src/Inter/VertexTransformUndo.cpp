#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>

#include "Interactor.h"
#include "UndoableActions.h"
#include "VertexTransformUndo.h"
#include "../App/EditWatcher.h"
#include "../App/SingletonRepo.h"
#include "../Curve/Mesh/Mesh.h"

namespace {

std::optional<std::vector<TransformVerticesAction::Point>> capturePoints(
        const Mesh& mesh, const VertexCoordinateChange& change) {
    std::unordered_map<Vertex*, std::size_t> affected;
    affected.reserve(change.pointCount());
    for (const auto& entry : change.entries()) {
        affected.emplace(entry.vertex, affected.size());
    }
    std::vector<TransformVerticesAction::Point> points(change.pointCount());
    std::size_t found = 0;
    const auto& vertices = mesh.getVerts();
    for (std::size_t ordinal = 0; ordinal < vertices.size(); ++ordinal) {
        const auto entry = affected.find(vertices[ordinal]);
        if (entry != affected.end()) {
            points[entry->second] = { ordinal, vertices[ordinal] };
            ++found;
        }
    }
    if (found != change.pointCount()) {
        return std::nullopt;
    }
    return points;
}

}

VertexTransformUndo::VertexTransformUndo(Interactor* itr) : interactor(itr) {
}

void VertexTransformUndo::clear() {
    pending = false;
    change.clear();
    replay = {};
    target = {};
    mesh = nullptr;
}

void VertexTransformUndo::stop() {
    auto& state = interactor->state;
    state.resetActionState();
    state.currentVertex = nullptr;
    state.currentCube = nullptr;
    state.singleXY.clear();
    state.singleHorz.clear();
    state.singleAll.clear();
    state.selectedFrame.clear();
}

bool VertexTransformUndo::admitted() const {
    return pending && target.resolve && target.resolve() == mesh && replay.admitted();
}

bool VertexTransformUndo::current() const {
    return admitted() && target.current && target.current();
}

void VertexTransformUndo::start() {
    clear();
    target = interactor->captureMeshMembershipTarget();
    mesh = target.resolve ? target.resolve() : nullptr;
    if (mesh == nullptr) {
        clear();
        return;
    }
    replay = interactor->captureTransformReplay();
    pending = true;
}

bool VertexTransformUndo::adoptApplied(const VertexValueBatch& packet) {
    if (!pending) {
        return true;
    }
    const bool pendingSourceCurrent = current();
    if (pendingSourceCurrent && change.adoptApplied(packet)) {
        return true;
    }
    const bool restored = packet.apply(VertexValueBatch::Direction::Inverse);
    jassert(restored);
    clear();
    if (pendingSourceCurrent) {
        stop();
    }
    return false;
}

void VertexTransformUndo::retire(Mesh& mesh, const std::vector<Vertex*>& vertices) {
    if (!pending || this->mesh != &mesh) {
        return;
    }
    for (auto* vertex : vertices) {
        if (change.contains(vertex)) {
            const bool pendingSourceCurrent = current();
            clear();
            if (pendingSourceCurrent) {
                stop();
            }
            return;
        }
    }
}

void VertexTransformUndo::commitIfPending() {
    if (!pending) {
        return;
    }
    constexpr std::uint32_t coordinateMask = (1u << (Vertex::Blue + 1)) - 1;
    if (!admitted() || !change.changed(coordinateMask)) {
        clear();
        return;
    }

    auto points = capturePoints(*mesh, change);
    if (!points) {
        clear();
        return;
    }

    auto* repo = interactor->getSingletonRepo();
    const int updateSource = interactor->getUpdateSource();
    auto action = std::make_unique<TransformVerticesAction>(repo, updateSource, mesh,
            std::move(target), std::move(*points), std::move(change), std::move(replay));
    clear();
    repo->get<EditWatcher>("EditWatcher").addAction(action.release());
}
