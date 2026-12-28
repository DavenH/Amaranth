#pragma once

#include <cstddef>
#include <functional>
#include <optional>

#include "../Curve/Mesh/MeshCubeConstruction.h"
#include "../Curve/Mesh/MeshCubeInsertion.h"

namespace MeshPointCreation {

enum class Order { Sorted, Append };
using Adjust = std::function<void(VertCube&)>;

// Quiet point construction and storage. The host supplies an exclusive mesh,
// owning prepared-source lifetime, admission, collision and history boundaries.
std::optional<MeshCubeInsertion> apply(Mesh& mesh, const MeshCubeConstruction::PointContext& point,
        const MorphPosition& ownerMorph, int xDimension, Order order, const Adjust& adjust = {},
        std::size_t* normalizationVisits = nullptr);

}
