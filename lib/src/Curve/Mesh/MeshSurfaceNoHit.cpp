#include <utility>

#include "Mesh.h"
#include "MeshSurfaceNoHit.h"

MeshSurfaceNoHit::MeshSurfaceNoHit(std::optional<MeshCubeRemoval> cleanup, std::size_t cubes) noexcept :
        cleanup       (std::move(cleanup))
    ,   originalCubes (cubes) {
}

MeshSurfaceNoHit::~MeshSurfaceNoHit() = default;
MeshSurfaceNoHit::MeshSurfaceNoHit(MeshSurfaceNoHit&&) noexcept = default;
MeshSurfaceNoHit& MeshSurfaceNoHit::operator=(MeshSurfaceNoHit&&) noexcept = default;

std::optional<MeshSurfaceNoHit> MeshSurfaceNoHit::apply(
        Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    // Original empty coalescing validates before collecting ownerless points.
    // Source admission supplies canonical reciprocal storage, as for Cut.
    mesh.validate();
    const auto free = mesh.freeVertices();
    std::optional<MeshCubeRemoval> cleanup;
    if (!free.empty()) {
        auto plan = MeshCubeRemovalPlan::selected(mesh, free, work);
        if (!plan) {
            return std::nullopt;
        }
        cleanup = MeshCubeRemoval::prepare(mesh, std::move(*plan), work);
        if (!cleanup || !cleanup->redo(mesh, work, beforeDetaching)) {
            return std::nullopt;
        }
    }
    return MeshSurfaceNoHit(std::move(cleanup), mesh.getCubes().size());
}

bool MeshSurfaceNoHit::isApplied(const Mesh& mesh) const { return canUndo(mesh); }

bool MeshSurfaceNoHit::canUndo(const Mesh& mesh) const {
    return applied && (!cleanup || cleanup->canUndo(mesh));
}

bool MeshSurfaceNoHit::canRedo(const Mesh& mesh) const {
    return !applied && (!cleanup || cleanup->canRedo(mesh));
}

bool MeshSurfaceNoHit::undo(Mesh& mesh, const MeshBeforeDetaching&, Counts* work) {
    if (!canUndo(mesh) || (cleanup && !cleanup->undo(mesh, work))) {
        return false;
    }
    applied = false;
    return true;
}

bool MeshSurfaceNoHit::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canRedo(mesh) || (cleanup && !cleanup->redo(mesh, work, beforeDetaching))) {
        return false;
    }
    applied = true;
    return true;
}
