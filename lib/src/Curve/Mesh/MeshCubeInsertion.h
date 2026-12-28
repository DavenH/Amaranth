#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>

#include "VertCube.h"
#include "MeshBeforeDetaching.h"
#include "VertexValueBatch.h"

class Mesh;

// One quiet cube insertion. The host owns target admission, collision testing,
// selection, history publication and preparation; no Mesh is retained here.
class MeshCubeInsertion final {
public:
    struct OwnedCube {
        std::unique_ptr<VertCube> cube;
        std::array<std::unique_ptr<Vertex>, VertCube::numVerts> vertices;
    };

    struct Entry {
        std::size_t index {};
        Vertex* vertex {};
    };

    static OwnedCube allocate();
    // Normalization is the already-applied packet from normalizeLinePhases.
    // Failure restores it; success adopts both its inverse and the new objects.
    static std::optional<MeshCubeInsertion> insert(Mesh& mesh, OwnedCube added,
            std::size_t cubeIndex, VertexValueBatch normalization = {});

    ~MeshCubeInsertion();
    MeshCubeInsertion(MeshCubeInsertion&&) noexcept;
    MeshCubeInsertion& operator=(MeshCubeInsertion&&) noexcept;
    MeshCubeInsertion(const MeshCubeInsertion&) = delete;
    MeshCubeInsertion& operator=(const MeshCubeInsertion&) = delete;

    VertCube* cube() const { return addedCube; }
    const std::array<Entry, VertCube::numVerts>& vertices() const { return entries; }
    std::size_t cubeIndex() const { return insertionIndex; }
    bool applied() const { return appliedState; }
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {});
    bool redo(Mesh& mesh);

private:
    MeshCubeInsertion(const Mesh& mesh, OwnedCube added, std::size_t cubeIndex, VertexValueBatch normalization);
    bool detachedValid() const;
    void attach(Mesh& mesh);
    void detach(Mesh& mesh);

    OwnedCube detached;
    std::array<Entry, VertCube::numVerts> entries;
    VertCube* addedCube {};
    std::size_t insertionIndex {};
    std::size_t originalVertices {};
    std::size_t originalCubes {};
    VertexValueBatch normalization;
    bool appliedState {};
};
