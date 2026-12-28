#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "MeshSelectionGeometry.h"
#include "../Curve/Mesh/MeshSurfaceConnection.h"

// One ordered Extrude command. Geometry stays in MeshSurfaceConnection;
// this command owns the original endpoint and real-corner selection policy.
class SurfaceExtrusion final {
public:
    struct Context {
        MeshSurfaceConnection::Context connection;
        Vertex2 pointer;
        MorphPosition interactionMorph;
        MeshSelectionGeometry::Viewport viewport;
    };

    struct Counts {
        std::size_t sourceStorageVisits {};
        std::size_t selectedVisits {};
        std::size_t attempts {};
        std::size_t collisions {};
        std::size_t accepted {};
        std::size_t selectionCornerVisits {};
        MeshSurfaceConnection::Counts connection;
    };

    static bool acceptsSelection(std::size_t count) { return count != 0; }
    static MeshSurfaceConnection::ValueEndpoint endpoint(
            const Vertex& source, const Dimensions& dimensions, const Vertex2& pointer);
    static std::optional<SurfaceExtrusion> apply(Mesh& mesh, std::vector<Vertex*> sources,
            const Context& context, CollisionDetector& collision,
            const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);

    ~SurfaceExtrusion();
    SurfaceExtrusion(SurfaceExtrusion&&) noexcept;
    SurfaceExtrusion& operator=(SurfaceExtrusion&&) noexcept;
    SurfaceExtrusion(const SurfaceExtrusion&) = delete;
    SurfaceExtrusion& operator=(const SurfaceExtrusion&) = delete;

    const std::vector<MeshSurfaceConnection>& connections() const { return children; }
    const std::vector<Vertex*>& selected() const { return continuation; }
    std::size_t beforeCubeCount() const;
    std::size_t beforeVertexCount() const;
    std::size_t afterCubeCount() const;
    std::size_t afterVertexCount() const;
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {}, Counts* work = nullptr);

private:
    SurfaceExtrusion(std::vector<MeshSurfaceConnection> children, std::vector<Vertex*> continuation) noexcept;
    void restoreUndone(Mesh& mesh, std::size_t first,
                       const MeshBeforeDetaching& beforeDetaching, Counts* work);
    void restoreRedone(Mesh& mesh, std::size_t count,
                       const MeshBeforeDetaching& beforeDetaching, Counts* work);

    std::vector<MeshSurfaceConnection> children;
    std::vector<Vertex*> continuation;
    bool appliedState { true };
};
