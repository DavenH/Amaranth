#include <type_traits>
#include <utility>

#include <Curve/Mesh/EnvelopeMesh.h>

#include "SurfaceAxeOperation.h"

SurfaceAxeOperation::SurfaceAxeOperation(Geometry geometry,
        std::optional<EnvelopeMarkerEditing::TopologyMembership> markers) noexcept :
        geometry (std::move(geometry))
    ,   markers  (std::move(markers)) {
}

SurfaceAxeOperation::~SurfaceAxeOperation() = default;
SurfaceAxeOperation::SurfaceAxeOperation(SurfaceAxeOperation&&) noexcept = default;
SurfaceAxeOperation& SurfaceAxeOperation::operator=(SurfaceAxeOperation&&) noexcept = default;

std::optional<SurfaceAxeOperation> SurfaceAxeOperation::apply(Mesh& mesh, const Dimensions& dimensions,
        const MorphPosition& morph, const MeshSurfaceCut::Segment& segment,
        const MeshBeforeDetaching& beforeDetaching, MeshSurfaceCut::TransferProperties transfer,
        MeshSurfaceCut::Counts* cutWork, MeshSurfaceNoHit::Counts* noHitWork) {
    auto* envelope = dynamic_cast<EnvelopeMesh*>(&mesh);
    std::optional<EnvelopeMarkerEditing::TopologyMembership> markers;
    if (envelope != nullptr) {
        if (!EnvelopeMarkerEditing::TopologyMembership::canonical(*envelope)) {
            return std::nullopt;
        }
        markers.emplace();
    }
    MeshSurfaceCut::Outcome outcome { MeshSurfaceCut::Outcome::Rejected };
    auto cut = MeshSurfaceCut::apply(mesh, dimensions, morph, segment, cutWork, beforeDetaching,
            [&](const VertCube& from, VertCube& low, VertCube& high) {
                if (transfer) {
                    transfer(from, low, high);
                } else {
                    MeshSurfaceCut::transferProperties(from, low, high);
                }
                if (markers) {
                    markers->replace(*envelope, from, &low, &high);
                }
            }, &outcome);
    if (cut) {
        if (markers && !markers->commitInitial(*envelope)) {
            const bool restored = cut->undo(mesh, beforeDetaching, cutWork);
            jassert(restored);
            return std::nullopt;
        }
        return SurfaceAxeOperation(std::move(*cut), std::move(markers));
    }
    if (outcome != MeshSurfaceCut::Outcome::NoHit) {
        return std::nullopt;
    }
    auto noHit = MeshSurfaceNoHit::apply(mesh, beforeDetaching, noHitWork);
    if (!noHit) {
        return std::nullopt;
    }
    return SurfaceAxeOperation(std::move(*noHit));
}

bool SurfaceAxeOperation::hasCut() const {
    return std::holds_alternative<MeshSurfaceCut>(geometry);
}

bool SurfaceAxeOperation::removal() const {
    const auto* noHit = std::get_if<MeshSurfaceNoHit>(&geometry);
    return noHit != nullptr && bool(noHit->removed());
}

const std::vector<Vertex*>& SurfaceAxeOperation::selected() const {
    if (const auto* cut = std::get_if<MeshSurfaceCut>(&geometry)) {
        return cut->selected();
    }
    static const std::vector<Vertex*> empty;
    return empty;
}

const MeshCubeRemoval* SurfaceAxeOperation::created() const {
    const auto* cut = std::get_if<MeshSurfaceCut>(&geometry);
    return cut != nullptr ? &cut->added() : nullptr;
}

const MeshCubeRemoval* SurfaceAxeOperation::detached(bool forward) const {
    if (const auto* cut = std::get_if<MeshSurfaceCut>(&geometry)) {
        return forward ? &cut->old() : &cut->added();
    }
    const auto& noHit = std::get<MeshSurfaceNoHit>(geometry);
    return forward && noHit.removed() ? &*noHit.removed() : nullptr;
}

std::size_t SurfaceAxeOperation::beforeCubeCount() const {
    return std::visit([](const auto& delta) { return delta.beforeCubeCount(); }, geometry);
}

std::size_t SurfaceAxeOperation::afterCubeCount() const {
    return std::visit([](const auto& delta) { return delta.afterCubeCount(); }, geometry);
}

bool SurfaceAxeOperation::markersAllow(const Mesh& mesh, bool forward) const {
    if (!markers) {
        return true;
    }
    const auto* envelope = dynamic_cast<const EnvelopeMesh*>(&mesh);
    return envelope != nullptr && markers->allows(*envelope, forward);
}

bool SurfaceAxeOperation::isApplied(const Mesh& mesh) const {
    return std::visit([&](const auto& delta) { return delta.isApplied(mesh); }, geometry)
            && markersAllow(mesh, false);
}

bool SurfaceAxeOperation::canUndo(const Mesh& mesh) const {
    return std::visit([&](const auto& delta) { return delta.canUndo(mesh); }, geometry)
            && markersAllow(mesh, false);
}

bool SurfaceAxeOperation::canRedo(const Mesh& mesh) const {
    return std::visit([&](const auto& delta) { return delta.canRedo(mesh); }, geometry)
            && markersAllow(mesh, true);
}

bool SurfaceAxeOperation::write(Mesh& mesh, bool forward, const MeshBeforeDetaching& beforeDetaching,
        MeshSurfaceCut::Counts* cutWork, MeshSurfaceNoHit::Counts* noHitWork) {
    const auto topology = [&] {
        return std::visit([&](auto& delta) {
            using Delta = std::decay_t<decltype(delta)>;
            if constexpr (std::is_same_v<Delta, MeshSurfaceCut>) {
                return forward ? delta.redo(mesh, beforeDetaching, cutWork)
                               : delta.undo(mesh, beforeDetaching, cutWork);
            } else {
                return forward ? delta.redo(mesh, beforeDetaching, noHitWork)
                               : delta.undo(mesh, beforeDetaching, noHitWork);
            }
        }, geometry);
    };
    if (markers) {
        auto* envelope = dynamic_cast<EnvelopeMesh*>(&mesh);
        return envelope != nullptr && markers->write(*envelope, forward, topology);
    }
    return topology();
}

bool SurfaceAxeOperation::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching,
        MeshSurfaceCut::Counts* cutWork, MeshSurfaceNoHit::Counts* noHitWork) {
    return write(mesh, false, beforeDetaching, cutWork, noHitWork);
}

bool SurfaceAxeOperation::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching,
        MeshSurfaceCut::Counts* cutWork, MeshSurfaceNoHit::Counts* noHitWork) {
    return write(mesh, true, beforeDetaching, cutWork, noHitWork);
}
