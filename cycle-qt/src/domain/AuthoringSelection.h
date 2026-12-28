#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <Curve/Mesh/Vertex.h>

class MorphPosition;

namespace CycleQt {

struct MorphCoordinates {
    float time;
    float red;
    float blue;
};

struct CubeSelectionSnapshot {
    std::array<MorphCoordinates, 8> corners {};
    int selectedCorner { -1 };
};

struct AuthoringSelectionSnapshot {
    std::optional<CubeSelectionSnapshot> cube;
    std::optional<std::array<float, Vertex::numElements>> closestGuideGains;
    std::size_t closestCubeCount {};
};

AuthoringSelectionSnapshot inspectAuthoringSelection(
        const std::vector<Vertex*>& selected, const MorphPosition& morph, bool envelope);

}
