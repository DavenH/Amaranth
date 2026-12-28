#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "Mesh2DSelection.h"
#include "../Curve/Mesh/SimpleIcpt.h"

// Quiet original surface slicing and endpoint queries. Callers retain admitted
// storage, locking, cache retirement and source/paint publication.
namespace MeshSurfaceSelection {

using Admission = Mesh2DSelection::Admission;
using InteractionMorph = std::function<MorphPosition()>;

struct Slice {
    const Dimensions& dimensions;
    const MorphPosition& morph;
    bool wraps;
    juce::Range<float> yLimits;
};

// Append in cube order, preserving both poles and every wrapped pair alias.
// The caller clears its cache at the original lifecycle boundary.
void appendPairs(std::vector<SimpleIcpt>& destination, const std::vector<VertCube*>& cubes,
                 const Slice& slice, VertCube::ReductionData& reduction);

struct Current {
    Vertex* vertex {};
    VertCube* cube {};
    int interceptIndex { -1 };
    int freeIndex { -1 };
};

struct Query {
    const std::vector<SimpleIcpt>& pairs;
    const std::vector<DepthVert>& viewable;
    const Dimensions& dimensions;
    MeshSelectionGeometry::Viewport viewport;
    Admission admission;
};

struct Result {
    Current current;
    bool changed {};
    bool repaint {};
};

// Morph is the existing quiet adjusted-position query, evaluated only when a
// winning intercept requires closestCorner. It must not publish or mutate storage.
Result locate(const Query& query, const Vertex2& pointer, const Current& previous,
              const InteractionMorph& morph);

struct BoxCounts {
    std::size_t pairVisits {};
    std::size_t cornerQueries {};
};

// Original 3D marquee queries both projected coordinates and restores the
// wrapped phase before closestCorner. Hits retain pair order and aliases.
std::vector<MeshSelectionGeometry::VertexMatch> interceptsInBox(
        const std::vector<SimpleIcpt>& pairs, const Dimensions& dimensions, const MorphPosition& interactionMorph,
        const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box,
        const std::function<int(Vertex*)>& indexOf = {}, const Admission& admission = {}, BoxCounts* work = nullptr);

}
