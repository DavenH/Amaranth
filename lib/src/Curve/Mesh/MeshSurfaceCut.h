#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "MeshCubeRemoval.h"
#include "MeshVertexCoalescing.h"
#include "Vertex2.h"
#include "../../Inter/Dimensions.h"
#include "../../Obj/MorphPosition.h"

// One owning surface cut. Geometry and quiet membership are shared by both
// frontends; hosts own admission, source preparation, selection and history.
class MeshSurfaceCut final {
public:
    enum class Outcome { Rejected, NoHit, Applied };

    struct Segment {
        Vertex2 start;
        Vertex2 end;
    };

    struct Counts {
        std::size_t cubeTests {};
        std::size_t slicedCubes {};
        std::size_t hitCubes {};
        std::size_t createdVertices {};
        std::size_t copiedCubePointers {};
        std::size_t copiedVertexPointers {};
        MeshVertexCoalescing::Counts coalescing;
        MeshCubeRemoval::Counts removed;
        MeshCubeRemoval::Counts added;
    };

    using TransferProperties = std::function<void(const VertCube&, VertCube&, VertCube&)>;

    static Segment verticalSegment(const Vertex2& centre, float radius);
    static void transferProperties(const VertCube& from, VertCube& low, VertCube& high);
    // No crossing returns no delta and writes no storage/history. A rejected
    // admitted write restores its original storage before returning no delta.
    static std::optional<MeshSurfaceCut> apply(Mesh& mesh, const Dimensions& dimensions,
            const MorphPosition& morph, const Segment& segment, Counts* work = nullptr,
            const MeshBeforeDetaching& beforeDetaching = {}, TransferProperties transfer = {},
            Outcome* outcome = nullptr);

    ~MeshSurfaceCut();
    MeshSurfaceCut(MeshSurfaceCut&&) noexcept;
    MeshSurfaceCut& operator=(MeshSurfaceCut&&) noexcept;
    MeshSurfaceCut(const MeshSurfaceCut&) = delete;
    MeshSurfaceCut& operator=(const MeshSurfaceCut&) = delete;

    const std::vector<Vertex*>& selected() const { return selection; }
    const MeshCubeRemoval& old() const { return removed; }
    const MeshCubeRemoval& added() const { return additions; }
    std::size_t beforeCubeCount() const { return originalCubes; }
    std::size_t beforeVertexCount() const { return originalVertices; }
    std::size_t afterCubeCount() const;
    std::size_t afterVertexCount() const;
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);

private:
    MeshSurfaceCut(MeshCubeRemoval removed, MeshCubeRemoval additions,
                   std::vector<Vertex*> selection, std::size_t vertices, std::size_t cubes) noexcept;

    MeshCubeRemoval removed;
    MeshCubeRemoval additions;
    std::vector<Vertex*> selection;
    std::size_t originalVertices {};
    std::size_t originalCubes {};
    bool applied { true };
};
