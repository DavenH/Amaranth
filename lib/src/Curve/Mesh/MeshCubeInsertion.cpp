#include <utility>

#include "Mesh.h"
#include "MeshCubeInsertion.h"

MeshCubeInsertion::OwnedCube MeshCubeInsertion::allocate() {
    OwnedCube added;
    added.cube = std::make_unique<VertCube>();
    for (std::size_t index = 0; index < VertCube::numVerts; ++index) {
        added.vertices[index] = std::make_unique<Vertex>();
        added.cube->setVertex(added.vertices[index].get(), int(index));
        added.vertices[index]->addOwner(added.cube.get());
    }
    added.cube->validate();
    return added;
}

MeshCubeInsertion::MeshCubeInsertion(const Mesh& mesh, OwnedCube added, std::size_t cubeIndex,
                                   VertexValueBatch normalization) :
        detached         (std::move(added))
    ,   addedCube        (detached.cube.get())
    ,   insertionIndex   (cubeIndex)
    ,   originalVertices (mesh.getVerts().size())
    ,   originalCubes    (mesh.getCubes().size())
    ,   normalization    (std::move(normalization)) {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        entries[index] = { originalVertices + index, detached.vertices[index].get() };
    }
}

MeshCubeInsertion::~MeshCubeInsertion() = default;
MeshCubeInsertion::MeshCubeInsertion(MeshCubeInsertion&&) noexcept = default;
MeshCubeInsertion& MeshCubeInsertion::operator=(MeshCubeInsertion&&) noexcept = default;

std::optional<MeshCubeInsertion> MeshCubeInsertion::insert(
        Mesh& mesh, OwnedCube added, std::size_t cubeIndex, VertexValueBatch normalization) {
    MeshCubeInsertion insertion(mesh, std::move(added), cubeIndex, std::move(normalization));
    if (!insertion.canRedo(mesh)) {
        const bool restored = insertion.normalization.apply(VertexValueBatch::Direction::Inverse);
        jassert(restored);
        return std::nullopt;
    }
    insertion.attach(mesh);
    return insertion;
}

bool MeshCubeInsertion::detachedValid() const {
    if (detached.cube.get() != addedCube || addedCube == nullptr) {
        return false;
    }
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].vertex == nullptr || detached.vertices[index].get() != entries[index].vertex
                || addedCube->getVertex(int(index)) != entries[index].vertex) {
            return false;
        }
    }
    return true;
}

bool MeshCubeInsertion::isApplied(const Mesh& mesh) const {
    if (!appliedState || mesh.getVerts().size() != originalVertices + entries.size()
            || mesh.getCubes().size() != originalCubes + 1 || mesh.getCubes()[insertionIndex] != addedCube) {
        return false;
    }
    for (const auto& entry : entries) {
        if (mesh.getVerts()[entry.index] != entry.vertex) {
            return false;
        }
    }
    return true;
}

bool MeshCubeInsertion::canUndo(const Mesh& mesh) const { return isApplied(mesh); }

bool MeshCubeInsertion::canRedo(const Mesh& mesh) const {
    return !appliedState && mesh.getVerts().size() == originalVertices && mesh.getCubes().size() == originalCubes
            && insertionIndex <= originalCubes && detachedValid();
}

void MeshCubeInsertion::attach(Mesh& mesh) {
    auto& vertices = mesh.getVerts();
    vertices.reserve(originalVertices + entries.size());
    auto& cubes = mesh.getCubes();
    cubes.reserve(originalCubes + 1);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        entries[index].vertex->addOwner(addedCube);
        vertices.push_back(detached.vertices[index].release());
    }
    cubes.insert(cubes.begin() + static_cast<std::ptrdiff_t>(insertionIndex), detached.cube.release());
    appliedState = true;
}

void MeshCubeInsertion::detach(Mesh& mesh) {
    mesh.getCubes().erase(mesh.getCubes().begin() + static_cast<std::ptrdiff_t>(insertionIndex));
    auto& vertices = mesh.getVerts();
    vertices.erase(vertices.begin() + static_cast<std::ptrdiff_t>(originalVertices), vertices.end());
    // The absent packet still owns this cube and its internal vertex links.
    detached.cube.reset(addedCube);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        detached.vertices[index].reset(entries[index].vertex);
    }
    appliedState = false;
}

bool MeshCubeInsertion::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching) {
    if (!canUndo(mesh) || !normalization.apply(VertexValueBatch::Direction::Inverse)) {
        return false;
    }
    if (beforeDetaching) {
        std::vector<Vertex*> vertices;
        vertices.reserve(entries.size());
        for (const auto& entry : entries) {
            vertices.push_back(entry.vertex);
        }
        beforeDetaching({ addedCube }, vertices);
    }
    detach(mesh);
    return true;
}

bool MeshCubeInsertion::redo(Mesh& mesh) {
    if (!canRedo(mesh) || !normalization.apply()) {
        return false;
    }
    attach(mesh);
    return true;
}
