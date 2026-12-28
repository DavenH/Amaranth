#include <utility>

#include <Curve/Mesh/EnvelopeMesh.h>

#include "MeshRemovalOperation.h"

MeshRemovalOperation::MeshRemovalOperation(MeshCubeRemoval geometry,
        std::optional<EnvelopeMarkerEditing::TopologyMembership> markers) noexcept :
        geometry (std::move(geometry))
    ,   markers  (std::move(markers)) {
}

std::optional<MeshRemovalOperation> MeshRemovalOperation::prepare(const Mesh& mesh, MeshCubeRemoval::Plan plan,
                                                                bool is3D, Counts* work) {
    // Original 2D deletion leaves marker pruning outside its topology inverse.
    const auto* envelope = is3D ? dynamic_cast<const EnvelopeMesh*>(&mesh) : nullptr;
    if (envelope != nullptr && !EnvelopeMarkerEditing::TopologyMembership::canonical(*envelope)) {
        return std::nullopt;
    }
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(plan), work);
    if (!removal) {
        return std::nullopt;
    }
    std::optional<EnvelopeMarkerEditing::TopologyMembership> markers;
    if (envelope != nullptr) {
        markers.emplace();
        for (const auto& entry : removal->cubes()) {
            markers->replace(*envelope, *entry.cube);
        }
    }
    return MeshRemovalOperation(std::move(*removal), std::move(markers));
}

bool MeshRemovalOperation::markersAllow(const Mesh& mesh, bool forward) const {
    if (!markers) {
        return true;
    }
    const auto* envelope = dynamic_cast<const EnvelopeMesh*>(&mesh);
    return envelope != nullptr && markers->allows(*envelope, forward);
}

bool MeshRemovalOperation::isApplied(const Mesh& mesh) const {
    return geometry.isApplied(mesh) && markersAllow(mesh, false);
}

bool MeshRemovalOperation::canUndo(const Mesh& mesh) const {
    return geometry.canUndo(mesh) && markersAllow(mesh, false);
}

bool MeshRemovalOperation::canRedo(const Mesh& mesh) const {
    return geometry.canRedo(mesh) && markersAllow(mesh, true);
}

bool MeshRemovalOperation::write(Mesh& mesh, bool forward, Counts* work,
                                 const MeshBeforeDetaching& beforeDetaching) {
    const auto topology = [&] {
        return forward ? geometry.redo(mesh, work, beforeDetaching) : geometry.undo(mesh, work);
    };
    if (markers) {
        auto* envelope = dynamic_cast<EnvelopeMesh*>(&mesh);
        return envelope != nullptr && markers->write(*envelope, forward, topology);
    }
    return topology();
}

bool MeshRemovalOperation::redo(Mesh& mesh, Counts* work, const MeshBeforeDetaching& beforeDetaching) {
    return write(mesh, true, work, beforeDetaching);
}

bool MeshRemovalOperation::undo(Mesh& mesh, Counts* work) {
    return write(mesh, false, work, {});
}
