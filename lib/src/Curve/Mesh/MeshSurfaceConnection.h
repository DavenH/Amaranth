#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "MeshCubeRemoval.h"
#include "../../Inter/Dimensions.h"
#include "../../Obj/MorphPosition.h"

class CollisionDetector;
class Mesh;

// One quiet Connect and its owning inverse. Sources retain admission,
// selection, preparation and history. Accepted state borrows no Mesh/provider.
class MeshSurfaceConnection final {
public:
    enum class Outcome { Rejected, Collision, Applied };

    struct Context {
        Dimensions dimensions;
        int primaryAxis {};
        MorphPosition offsetPosition;
        MorphPosition ownerMorph;
        bool validateCollisions { true };
    };

    struct ValueEndpoint {
        std::array<float, Vertex::numElements> values {};
    };

    struct Counts {
        std::size_t vertexVisits {};
        std::size_t cubeVisits {};
        std::size_t ownerVisits {};
        std::size_t createdVertices {};
        std::size_t collisionChecks {};
        MeshCubeRemoval::Counts removed;
        MeshCubeRemoval::Counts added;
    };

    static bool acceptsSelection(std::size_t count) { return count == 2; }
    static std::optional<MeshSurfaceConnection> apply(Mesh& mesh, Vertex* a, Vertex* b,
            const Context& context, CollisionDetector& collision,
            const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr,
            Outcome* outcome = nullptr);

    static std::optional<MeshSurfaceConnection> extend(Mesh& mesh, Vertex* source,
            const ValueEndpoint& endpoint, const Context& context, CollisionDetector& collision,
            const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr,
            Outcome* outcome = nullptr);

    ~MeshSurfaceConnection();
    MeshSurfaceConnection(MeshSurfaceConnection&&) noexcept;
    MeshSurfaceConnection& operator=(MeshSurfaceConnection&&) noexcept;
    MeshSurfaceConnection(const MeshSurfaceConnection&) = delete;
    MeshSurfaceConnection& operator=(const MeshSurfaceConnection&) = delete;

    VertCube* cube() const { return additions.cubes().front().cube; }
    const MeshCubeRemoval& added() const { return additions; }
    const std::optional<MeshCubeRemoval>& removed() const { return endpoints; }
    std::size_t beforeCubeCount() const { return originalCubes; }
    std::size_t beforeVertexCount() const { return originalVertices; }
    std::size_t afterCubeCount() const;
    std::size_t afterVertexCount() const;
    bool applied() const { return appliedState; }
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);

private:
    static std::optional<MeshSurfaceConnection> write(Mesh& mesh, Vertex* a, Vertex* b,
            const Vertex* valueOnly, const Context& context, CollisionDetector& collision,
            const MeshBeforeDetaching& beforeDetaching, Counts* work, Outcome* outcome);

    MeshSurfaceConnection(std::optional<MeshCubeRemoval> endpoints, MeshCubeRemoval additions,
                          std::size_t vertices, std::size_t cubes) noexcept;

    std::optional<MeshCubeRemoval> endpoints;
    MeshCubeRemoval additions;
    std::size_t originalVertices {};
    std::size_t originalCubes {};
    bool appliedState { true };
};
