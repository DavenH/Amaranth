#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "VertCube.h"

class Mesh;

namespace MeshCubeRemovalPlan {

struct CubeEntry {
    std::size_t index {};
    VertCube* cube {};
    std::array<Vertex*, VertCube::numVerts> corners {};
};

struct VertexEntry {
    std::size_t index {};
    Vertex* vertex {};
};

struct Plan {
    std::size_t vertexCount {};
    std::size_t cubeCount {};
    std::vector<CubeEntry> cubes;
    std::vector<VertexEntry> vertices;
};

struct Counts {
    std::size_t selectedVisits {};
    std::size_t vertexVisits {};
    std::size_t cubeVisits {};
    std::size_t cornerVisits {};
    std::size_t ownerVisits {};
};

// Original hidden erase: all selected owners, their orphaned vertices, and
// selected free points. Range/Pencil removal uses a separate planner.
std::optional<Plan> selected(const Mesh& mesh, const std::vector<Vertex*>& selected,
                             Counts* work = nullptr);

// Original Pencil/auto-modeller removal: overlapping cubes in [start, end),
// and only corners which had one owner before any cube was removed.
std::optional<Plan> range(const Mesh& mesh, juce::Range<float> interval,
                         const MorphPosition& morph, int xDimension,
                         VertCube::ReductionData& reduction, Counts* work = nullptr);

}
