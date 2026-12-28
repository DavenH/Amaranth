#pragma once

#include <cstddef>
#include <optional>

#include "MeshCubeRemoval.h"

// The original Axe command still owns history and cleanup when no line crosses.
// Only absent free points are owned; identity replay changes no Mesh content.
class MeshSurfaceNoHit final {
public:
    using Counts = MeshCubeRemoval::Counts;

    static std::optional<MeshSurfaceNoHit> apply(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {},
                                                Counts* work = nullptr);

    ~MeshSurfaceNoHit();
    MeshSurfaceNoHit(MeshSurfaceNoHit&&) noexcept;
    MeshSurfaceNoHit& operator=(MeshSurfaceNoHit&&) noexcept;
    MeshSurfaceNoHit(const MeshSurfaceNoHit&) = delete;
    MeshSurfaceNoHit& operator=(const MeshSurfaceNoHit&) = delete;

    const std::optional<MeshCubeRemoval>& removed() const { return cleanup; }
    std::size_t beforeCubeCount() const { return originalCubes; }
    std::size_t afterCubeCount() const { return originalCubes; }
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);

private:
    MeshSurfaceNoHit(std::optional<MeshCubeRemoval> cleanup, std::size_t cubes) noexcept;

    std::optional<MeshCubeRemoval> cleanup;
    std::size_t originalCubes {};
    bool applied { true };
};
