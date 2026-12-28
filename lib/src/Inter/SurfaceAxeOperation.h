#pragma once

#include <optional>
#include <variant>

#include <Curve/Mesh/MeshSurfaceCut.h>
#include <Curve/Mesh/MeshSurfaceNoHit.h>

#include "EnvelopeMarkerEditing.h"

// One Axe command owns both geometry and affected Envelope marker membership.
// Admission, source preparation, selection and history stay with the host.
class SurfaceAxeOperation final {
public:
    static std::optional<SurfaceAxeOperation> apply(Mesh& mesh, const Dimensions& dimensions,
            const MorphPosition& morph, const MeshSurfaceCut::Segment& segment,
            const MeshBeforeDetaching& beforeDetaching = {},
            MeshSurfaceCut::TransferProperties transfer = {},
            MeshSurfaceCut::Counts* cutWork = nullptr, MeshSurfaceNoHit::Counts* noHitWork = nullptr);

    ~SurfaceAxeOperation();
    SurfaceAxeOperation(SurfaceAxeOperation&&) noexcept;
    SurfaceAxeOperation& operator=(SurfaceAxeOperation&&) noexcept;
    SurfaceAxeOperation(const SurfaceAxeOperation&) = delete;
    SurfaceAxeOperation& operator=(const SurfaceAxeOperation&) = delete;

    bool hasCut() const;
    bool removal() const;
    const std::vector<Vertex*>& selected() const;
    const MeshCubeRemoval* created() const;
    const MeshCubeRemoval* detached(bool forward) const;
    std::size_t beforeCubeCount() const;
    std::size_t afterCubeCount() const;
    bool isApplied(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {},
              MeshSurfaceCut::Counts* cutWork = nullptr, MeshSurfaceNoHit::Counts* noHitWork = nullptr);
    bool redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching = {},
              MeshSurfaceCut::Counts* cutWork = nullptr, MeshSurfaceNoHit::Counts* noHitWork = nullptr);

private:
    using Geometry = std::variant<MeshSurfaceCut, MeshSurfaceNoHit>;

    explicit SurfaceAxeOperation(Geometry geometry,
            std::optional<EnvelopeMarkerEditing::TopologyMembership> markers = {}) noexcept;
    bool write(Mesh& mesh, bool forward, const MeshBeforeDetaching& beforeDetaching,
               MeshSurfaceCut::Counts* cutWork, MeshSurfaceNoHit::Counts* noHitWork);
    bool markersAllow(const Mesh& mesh, bool forward) const;

    Geometry geometry;
    std::optional<EnvelopeMarkerEditing::TopologyMembership> markers;
};
