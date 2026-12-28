#include <Inter/MeshSelectionGeometry.h>
#include <Inter/VertexPropertyEditing.h>

#include "AuthoringSelection.h"

namespace CycleQt {

AuthoringSelectionSnapshot inspectAuthoringSelection(
        const std::vector<Vertex*>& selected, const MorphPosition& morph, bool envelope) {
    AuthoringSelectionSnapshot result;
    if (selected.empty() || selected.front() == nullptr) {
        return result;
    }
    VertCube::ReductionData reduction;
    auto* cube = MeshSelectionGeometry::closestOwner(*selected.front(), morph, envelope, reduction);
    result.closestCubeCount = cube != nullptr ? 1 : 0;
    if (cube != nullptr) {
        auto& gains = result.closestGuideGains.emplace();
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            gains[static_cast<std::size_t>(dimension)] = cube->guideCurveGainAt(dimension);
        }
    }
    const auto feedback = VertexPropertyEditing::selectedCube(selected, { cube });
    if (feedback.cube == nullptr) {
        return result;
    }
    CubeSelectionSnapshot snapshot;
    snapshot.selectedCorner = feedback.cube->indexOf(feedback.vertex);
    for (std::size_t index = 0; index < snapshot.corners.size(); ++index) {
        const auto* corner = feedback.cube->lineVerts[index];
        snapshot.corners[index] = { corner->values[Vertex::Time], corner->values[Vertex::Red], corner->values[Vertex::Blue] };
    }
    result.cube = snapshot;
    return result;
}

}
