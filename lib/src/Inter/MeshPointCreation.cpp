#include <utility>

#include "MeshPointCreation.h"
#include "MeshVertexMovement.h"
#include "../Curve/Mesh/Mesh.h"

std::optional<MeshCubeInsertion> MeshPointCreation::apply(Mesh& mesh,
        const MeshCubeConstruction::PointContext& point, const MorphPosition& ownerMorph,
        int xDimension, Order order, const Adjust& adjust, std::size_t* normalizationVisits) {
    if (&point.mesh != &mesh) {
        return std::nullopt;
    }
    auto added = MeshCubeInsertion::allocate();
    VertCube::ReductionData reduction;
    if (!MeshCubeConstruction::point(*added.cube, point, reduction)) {
        return std::nullopt;
    }
    auto normalization = MeshVertexMovement::normalizeLinePhases(mesh, point.wraps, normalizationVisits);
    if (adjust) {
        adjust(*added.cube);
    }
    const auto index = order == Order::Append ? mesh.getCubes().size()
            : MeshCubeConstruction::insertionIndex(mesh, *added.cube, ownerMorph, xDimension);
    return MeshCubeInsertion::insert(mesh, std::move(added), index, std::move(normalization));
}
