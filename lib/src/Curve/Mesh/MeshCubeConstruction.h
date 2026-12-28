#pragma once

#include <cstddef>
#include <vector>

#include <Obj/MorphPosition.h>

#include "VertCube.h"

class Mesh;
struct Intercept;

namespace MeshCubeConstruction {
    struct PointContext {
        const Mesh& mesh;
        const std::vector<Intercept>& helperIntercepts;
        std::size_t interceptCount;
        MorphPosition interactionMorph;
        MorphPosition box;
        float phase {};
        float amplitude {};
        float curve {};
        int yDimension {};
        bool wraps {};
        bool is3D {};
    };

    // A removed 2D single-intercept source must remain owned by the caller until
    // construction completes. False leaves the new cube outside the live mesh.
    bool point(VertCube& added, const PointContext& context, VertCube::ReductionData& reduction);
    MorphPosition constrainInsertionBox(MorphPosition position, float minimumLength);
    void initialisePoint(VertCube& cube, const MorphPosition& box, float phase, float amplitude);
    void finishPoint(VertCube& cube, float curve);
    std::size_t insertionIndex(const Mesh& mesh, const VertCube& added, const MorphPosition& ownerMorph, int xDimension);
}
