#pragma once

#include <memory>
#include <optional>
#include <unordered_set>
#include <vector>

#include "MeshCubeRemovalPlan.h"
#include "MeshBeforeDetaching.h"

class Mesh;
class MeshSurfaceCut;

// Quiet removal ownership. Only absent cubes/vertices and changed owner links
// are retained; the source host owns admission, history and prepared aliases.
class MeshCubeRemoval final {
public:
    using Plan = MeshCubeRemovalPlan::Plan;
    using CubeEntry = MeshCubeRemovalPlan::CubeEntry;
    using VertexEntry = MeshCubeRemovalPlan::VertexEntry;
    using Counts = MeshCubeRemovalPlan::Counts;

    static std::optional<MeshCubeRemoval> prepare(const Mesh& mesh, Plan plan, Counts* work = nullptr);

    ~MeshCubeRemoval();
    MeshCubeRemoval(MeshCubeRemoval&&) noexcept;
    MeshCubeRemoval& operator=(MeshCubeRemoval&&) noexcept;
    MeshCubeRemoval(const MeshCubeRemoval&) = delete;
    MeshCubeRemoval& operator=(const MeshCubeRemoval&) = delete;

    const std::vector<CubeEntry>& cubes() const { return plan.cubes; }
    const std::vector<VertexEntry>& vertices() const { return plan.vertices; }
    bool applied() const { return appliedState; }
    bool isApplied(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool redo(Mesh& mesh, Counts* work = nullptr, const MeshBeforeDetaching& beforeDetaching = {});
    bool undo(Mesh& mesh, Counts* work = nullptr);

private:
    friend class MeshSurfaceCut;

    // Only a shared Cut may transfer exact objects removed by its initial write.
    // Validate every staged owner before accepting any custody.
    bool adoptRemoved(const Mesh& mesh, std::vector<std::unique_ptr<VertCube>>& cubes,
                      std::vector<std::unique_ptr<Vertex>>& vertices);

    struct OwnerEdge {
        int index {};
        VertCube* cube {};
    };

    struct SharedPoint {
        VertexEntry point;
        std::size_t afterIndex {};
        int ownerCount {};
        std::vector<OwnerEdge> removed;
    };

    explicit MeshCubeRemoval(Plan plan);
    bool captureOwners(const Mesh& mesh, Counts* work);
    bool captureOwnerLinks(const VertexEntry& point, std::size_t removedBefore,
                           std::unordered_set<VertCube*> expected, bool detached, Counts* work);
    bool membershipMatches(const Mesh& mesh, bool absent, Counts* work = nullptr) const;
    bool ownersMatch(bool absent, Counts* work = nullptr) const;
    bool cornersMatch(Counts* work = nullptr) const;
    void removeOwners(Counts* work);
    void restoreOwners(Counts* work);

    Plan plan;
    std::unordered_set<VertCube*> removedCubes;
    std::vector<SharedPoint> shared;
    std::vector<std::vector<OwnerEdge>> retainedOwners;
    std::vector<std::unique_ptr<VertCube>> detachedCubes;
    std::vector<std::unique_ptr<Vertex>> detachedVertices;
    bool appliedState {};
};
