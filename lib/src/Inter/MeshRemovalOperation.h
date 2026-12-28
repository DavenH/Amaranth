#pragma once

#include <optional>

#include <Curve/Mesh/MeshCubeRemoval.h>

#include "EnvelopeMarkerEditing.h"

// Ordinary owning removal plus affected ancillary membership. Hosts retain
// selection, target admission, source preparation and the two history roles.
class MeshRemovalOperation final {
public:
    using Counts = MeshCubeRemoval::Counts;

    static std::optional<MeshRemovalOperation> prepare(const Mesh& mesh, MeshCubeRemoval::Plan plan,
                                                       bool is3D, Counts* work = nullptr);

    MeshRemovalOperation(MeshRemovalOperation&&) noexcept = default;
    MeshRemovalOperation& operator=(MeshRemovalOperation&&) noexcept = default;
    MeshRemovalOperation(const MeshRemovalOperation&) = delete;
    MeshRemovalOperation& operator=(const MeshRemovalOperation&) = delete;

    const MeshCubeRemoval& storage() const { return geometry; }
    const std::vector<MeshCubeRemoval::CubeEntry>& cubes() const { return geometry.cubes(); }
    const std::vector<MeshCubeRemoval::VertexEntry>& vertices() const { return geometry.vertices(); }
    bool isApplied(const Mesh& mesh) const;
    bool canRedo(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;
    bool redo(Mesh& mesh, Counts* work = nullptr, const MeshBeforeDetaching& beforeDetaching = {});
    bool undo(Mesh& mesh, Counts* work = nullptr);

private:
    MeshRemovalOperation(MeshCubeRemoval geometry,
                         std::optional<EnvelopeMarkerEditing::TopologyMembership> markers) noexcept;
    bool markersAllow(const Mesh& mesh, bool forward) const;
    bool write(Mesh& mesh, bool forward, Counts* work, const MeshBeforeDetaching& beforeDetaching);

    MeshCubeRemoval geometry;
    std::optional<EnvelopeMarkerEditing::TopologyMembership> markers;
};
