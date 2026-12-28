#include <algorithm>
#include <unordered_set>
#include <utility>

#include "SurfaceExtrusion.h"
#include "../Array/VecOps.h"
#include "../Curve/Mesh/CollisionDetector.h"
#include "../Curve/Mesh/Mesh.h"

namespace {

// The staging scope borrows only while apply runs. Accepted history retains
// the owning children and actual corners, never the source or the collider.
class InitialExtrusion final {
public:
    InitialExtrusion(Mesh& mesh, std::vector<MeshSurfaceConnection>& children,
                     const MeshBeforeDetaching& detaching, SurfaceExtrusion::Counts* work) :
            mesh      (mesh)
        ,   children  (children)
        ,   detaching (detaching)
        ,   work      (work) {
    }

    ~InitialExtrusion() {
        if (!committed) {
            for (auto child = children.rbegin(); child != children.rend(); ++child) {
                const bool restored = child->undo(mesh, detaching, work != nullptr ? &work->connection : nullptr);
                jassert(restored);
            }
        }
    }

    void commit() noexcept { committed = true; }

private:
    Mesh& mesh;
    std::vector<MeshSurfaceConnection>& children;
    const MeshBeforeDetaching& detaching;
    SurfaceExtrusion::Counts* work;
    bool committed {};
};

}

SurfaceExtrusion::SurfaceExtrusion(
        std::vector<MeshSurfaceConnection> children, std::vector<Vertex*> continuation) noexcept :
        children     (std::move(children))
    ,   continuation (std::move(continuation)) {
}

SurfaceExtrusion::~SurfaceExtrusion() = default;
SurfaceExtrusion::SurfaceExtrusion(SurfaceExtrusion&&) noexcept = default;
SurfaceExtrusion& SurfaceExtrusion::operator=(SurfaceExtrusion&&) noexcept = default;

MeshSurfaceConnection::ValueEndpoint SurfaceExtrusion::endpoint(
        const Vertex& source, const Dimensions& dimensions, const Vertex2& pointer) {
    MeshSurfaceConnection::ValueEndpoint result;
    VecOps::copy(source.values, result.values.data(), Vertex::numElements);
    const Vertex2 offset = (pointer - Vertex2(source.values[dimensions.x], source.values[dimensions.y])) * 0.02f;
    result.values[dimensions.x] = source.values[dimensions.x] + offset.x;
    result.values[dimensions.y] = source.values[dimensions.y] + offset.y;
    return result;
}

std::optional<SurfaceExtrusion> SurfaceExtrusion::apply(Mesh& mesh, std::vector<Vertex*> sources,
        const Context& context, CollisionDetector& collision, const MeshBeforeDetaching& beforeDetaching,
        Counts* work) {
    if (!acceptsSelection(sources.size())) {
        return std::nullopt;
    }
    // Detachment may clear logical selection. Own its one ordered pointer
    // capture; native callers may move the list captured before preparation.
    const std::unordered_set<Vertex*> stored(mesh.getVerts().begin(), mesh.getVerts().end());
    if (work != nullptr) {
        work->sourceStorageVisits += mesh.getVerts().size();
        work->selectedVisits += sources.size();
    }
    for (auto* source : sources) {
        if (source == nullptr || stored.count(source) == 0) {
            return std::nullopt;
        }
    }
    std::vector<MeshSurfaceConnection> children;
    std::vector<Vertex*> continuation;
    children.reserve(sources.size());
    continuation.reserve(sources.size());
    const MeshBeforeDetaching detaching = [&](const auto& cubes, const auto& vertices) {
        for (auto* cube : cubes) {
            collision.retireCube(cube);
        }
        if (beforeDetaching) {
            beforeDetaching(cubes, vertices);
        }
    };
    InitialExtrusion initial(mesh, children, detaching, work);
    for (auto* source : sources) {
        if (work != nullptr) {
            ++work->attempts;
        }
        MeshSurfaceConnection::Outcome outcome { MeshSurfaceConnection::Outcome::Rejected };
        auto connection = MeshSurfaceConnection::extend(mesh, source,
                endpoint(*source, context.connection.dimensions, context.pointer),
                context.connection, collision, detaching, work != nullptr ? &work->connection : nullptr, &outcome);
        if (!connection) {
            if (work != nullptr && outcome == MeshSurfaceConnection::Outcome::Collision) {
                ++work->collisions;
            }
            continue;
        }
        children.push_back(std::move(*connection));
        auto* corner = MeshSelectionGeometry::closestCorner(*children.back().cube(), context.connection.dimensions,
                context.pointer, context.interactionMorph, context.viewport);
        if (work != nullptr) {
            ++work->accepted;
            work->selectionCornerVisits += VertCube::numVerts;
        }
        if (corner == nullptr) {
            return std::nullopt;
        }
        continuation.push_back(corner);
    }
    if (children.empty()) {
        return std::nullopt;
    }
    SurfaceExtrusion result(std::move(children), std::move(continuation));
    initial.commit();
    return result;
}

std::size_t SurfaceExtrusion::beforeCubeCount() const { return children.front().beforeCubeCount(); }
std::size_t SurfaceExtrusion::beforeVertexCount() const { return children.front().beforeVertexCount(); }
std::size_t SurfaceExtrusion::afterCubeCount() const { return children.back().afterCubeCount(); }
std::size_t SurfaceExtrusion::afterVertexCount() const { return children.back().afterVertexCount(); }

bool SurfaceExtrusion::isApplied(const Mesh& mesh) const {
    return appliedState && !children.empty()
            && std::all_of(children.begin(), children.end(), [](const auto& child) { return child.applied(); })
            && children.back().isApplied(mesh);
}

bool SurfaceExtrusion::canUndo(const Mesh& mesh) const { return isApplied(mesh); }

bool SurfaceExtrusion::canRedo(const Mesh& mesh) const {
    return !appliedState && !children.empty()
            && std::none_of(children.begin(), children.end(), [](const auto& child) { return child.applied(); })
            && children.front().canRedo(mesh);
}

void SurfaceExtrusion::restoreUndone(Mesh& mesh, std::size_t first,
        const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    for (std::size_t index = first; index < children.size(); ++index) {
        const bool restored = children[index].redo(mesh, beforeDetaching, work != nullptr ? &work->connection : nullptr);
        jassert(restored);
    }
}

void SurfaceExtrusion::restoreRedone(Mesh& mesh, std::size_t count,
        const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    while (count > 0) {
        const bool restored = children[--count].undo(mesh, beforeDetaching, work != nullptr ? &work->connection : nullptr);
        jassert(restored);
    }
}

bool SurfaceExtrusion::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canUndo(mesh)) {
        return false;
    }
    for (std::size_t index = children.size(); index > 0; --index) {
        if (!children[index - 1].undo(mesh, beforeDetaching, work != nullptr ? &work->connection : nullptr)) {
            restoreUndone(mesh, index, beforeDetaching, work);
            return false;
        }
    }
    appliedState = false;
    return true;
}

bool SurfaceExtrusion::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canRedo(mesh)) {
        return false;
    }
    for (std::size_t index = 0; index < children.size(); ++index) {
        if (!children[index].redo(mesh, beforeDetaching, work != nullptr ? &work->connection : nullptr)) {
            restoreRedone(mesh, index, beforeDetaching, work);
            return false;
        }
    }
    appliedState = true;
    return true;
}
