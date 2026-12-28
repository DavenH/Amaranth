#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "MeshCubeInsertion.h"
#include "MeshCubeRemoval.h"

class Mesh;

// One quiet fitted-path replacement. Each appended insertion retains its own
// normalization stage; replay restores completed stages if a later one conflicts.
class MeshCubeReplacement final {
public:
    static std::optional<MeshCubeReplacement> begin(
            Mesh& mesh, std::optional<MeshCubeRemoval> removal = std::nullopt,
            const MeshBeforeDetaching& beforeDetaching = {});

    MeshCubeReplacement(MeshCubeReplacement&&) noexcept;
    MeshCubeReplacement& operator=(MeshCubeReplacement&&) noexcept;
    MeshCubeReplacement(const MeshCubeReplacement&) = delete;
    MeshCubeReplacement& operator=(const MeshCubeReplacement&) = delete;
    ~MeshCubeReplacement();

    // The caller still owns an applied insertion when admission fails.
    bool appendApplied(const Mesh& mesh, MeshCubeInsertion&& insertion);
    bool isApplied(const Mesh& mesh) const;
    // Normalization depends on intermediate stages. Replay validates each stage
    // and restores its completed prefix on failure; these only admit its start.
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {});
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {});

    const std::optional<MeshCubeRemoval>& removed() const { return removal; }
    const std::vector<MeshCubeInsertion>& insertions() const { return additions; }
    std::size_t beforeCubeCount() const { return originalCubes; }
    std::size_t afterCubeCount() const;
    std::size_t beforeVertexCount() const { return originalVertices; }
    std::size_t afterVertexCount() const;

private:
    MeshCubeReplacement(const Mesh& mesh, std::optional<MeshCubeRemoval> removal);
    void restoreUndone(Mesh& mesh, std::size_t first);
    void restoreRedone(Mesh& mesh, std::size_t count, const MeshBeforeDetaching& beforeDetaching);

    std::optional<MeshCubeRemoval> removal;
    std::vector<MeshCubeInsertion> additions;
    std::size_t originalVertices {};
    std::size_t originalCubes {};
    bool applied {};
};
