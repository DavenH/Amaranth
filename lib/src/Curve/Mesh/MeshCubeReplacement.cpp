#include <utility>

#include "Mesh.h"
#include "MeshCubeReplacement.h"

MeshCubeReplacement::MeshCubeReplacement(const Mesh& mesh, std::optional<MeshCubeRemoval> removal) :
        removal          (std::move(removal))
    ,   originalVertices (mesh.getVerts().size())
    ,   originalCubes    (mesh.getCubes().size()) {
}

MeshCubeReplacement::~MeshCubeReplacement() = default;
MeshCubeReplacement::MeshCubeReplacement(MeshCubeReplacement&&) noexcept = default;
MeshCubeReplacement& MeshCubeReplacement::operator=(MeshCubeReplacement&&) noexcept = default;

std::optional<MeshCubeReplacement> MeshCubeReplacement::begin(
        Mesh& mesh, std::optional<MeshCubeRemoval> removal, const MeshBeforeDetaching& beforeDetaching) {
    MeshCubeReplacement result(mesh, std::move(removal));
    if (result.removal && !result.removal->redo(mesh, nullptr, beforeDetaching)) {
        return std::nullopt;
    }
    result.applied = true;
    return result;
}

std::size_t MeshCubeReplacement::afterCubeCount() const {
    return originalCubes - (removal ? removal->cubes().size() : 0) + additions.size();
}

std::size_t MeshCubeReplacement::afterVertexCount() const {
    return originalVertices - (removal ? removal->vertices().size() : 0)
            + additions.size() * VertCube::numVerts;
}

bool MeshCubeReplacement::appendApplied(const Mesh& mesh, MeshCubeInsertion&& insertion) {
    if (!applied || mesh.getCubes().size() != afterCubeCount() + 1
            || mesh.getVerts().size() != afterVertexCount() + VertCube::numVerts
            || insertion.cubeIndex() != afterCubeCount() || !insertion.isApplied(mesh)) {
        return false;
    }
    additions.push_back(std::move(insertion));
    return true;
}

bool MeshCubeReplacement::isApplied(const Mesh& mesh) const {
    if (!applied || mesh.getCubes().size() != afterCubeCount()
            || mesh.getVerts().size() != afterVertexCount()) {
        return false;
    }
    if (additions.empty()) {
        return !removal || removal->isApplied(mesh);
    }
    for (const auto& insertion : additions) {
        if (!insertion.applied() || mesh.getCubes()[insertion.cubeIndex()] != insertion.cube()) {
            return false;
        }
        for (const auto& entry : insertion.vertices()) {
            if (mesh.getVerts()[entry.index] != entry.vertex) {
                return false;
            }
        }
    }
    return !removal || removal->applied();
}

bool MeshCubeReplacement::canUndo(const Mesh& mesh) const {
    return isApplied(mesh);
}

bool MeshCubeReplacement::canRedo(const Mesh& mesh) const {
    return !applied && mesh.getCubes().size() == originalCubes
            && mesh.getVerts().size() == originalVertices;
}

void MeshCubeReplacement::restoreUndone(Mesh& mesh, std::size_t first) {
    for (std::size_t index = first; index < additions.size(); ++index) {
        const bool restored = additions[index].redo(mesh);
        jassert(restored);
    }
}

void MeshCubeReplacement::restoreRedone(Mesh& mesh, std::size_t count, const MeshBeforeDetaching& beforeDetaching) {
    while (count > 0) {
        const bool restored = additions[--count].undo(mesh, beforeDetaching);
        jassert(restored);
    }
    if (removal) {
        const bool restored = removal->undo(mesh);
        jassert(restored);
    }
}

bool MeshCubeReplacement::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching) {
    if (!isApplied(mesh)) {
        return false;
    }
    for (std::size_t index = additions.size(); index > 0; --index) {
        if (!additions[index - 1].undo(mesh, beforeDetaching)) {
            restoreUndone(mesh, index);
            return false;
        }
    }
    if (removal && !removal->undo(mesh)) {
        restoreUndone(mesh, 0);
        return false;
    }
    applied = false;
    return true;
}

bool MeshCubeReplacement::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching) {
    if (!canRedo(mesh) || (removal && !removal->redo(mesh, nullptr, beforeDetaching))) {
        return false;
    }
    for (std::size_t index = 0; index < additions.size(); ++index) {
        if (!additions[index].redo(mesh)) {
            restoreRedone(mesh, index, beforeDetaching);
            return false;
        }
    }
    applied = true;
    return true;
}
