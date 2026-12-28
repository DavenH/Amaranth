#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "MeshSelectionGeometry.h"
#include "../Array/BufferXY.h"

namespace SelectionTransform {

struct PivotPoint {
    Vertex2 position;
    bool includeInCentre { true };
};

using Pivots = std::array<Vertex2, 5>;

PivotPoint pivotPoint(const Vertex2& position, bool wrapsPhase, bool includeInCentre = true);

// Preserve the original edge order: left, bottom, right, top, interior move.
struct Frame {
    int handle { -1 };
    bool affectedX {};
    bool affectedY {};
    Vertex2 displacement;
    float scale { 1.f };
    float pivot {};
};

Pivots pivots(const std::vector<PivotPoint>& points);
Frame frame(int handle, bool centred, const Vertex2& start, const Vertex2& current,
            juce::Rectangle<int> expandedBox, const MeshSelectionGeometry::Viewport& viewport,
            const Pivots& pivots);
Vertex2 proposal(const Frame& frame, const Vertex2& origin);
Vertex2 limitPosition(const Frame& frame, Vertex2 value,
                      juce::Range<float> xLimits, juce::Range<float> yLimits);
Vertex2 position(const Frame& frame, const Vertex2& origin,
                 juce::Range<float> xLimits, juce::Range<float> yLimits);
// Uniform contiguous selections use block operations. Sparse C1 frames with
// per-vertex limits use position() without changing their target expansion.
void apply(const Frame& frame, Buffer<const float> originX, Buffer<const float> originY,
           BufferXY target, juce::Range<float> xLimits, juce::Range<float> yLimits);
// Edge corners retain their press-time pixels. Move callers reproject the moved
// selected points through selectionBox instead of transforming these corners.
void transformCorners(const Frame& frame, const Vertex2* origins, Vertex2* target,
                      std::size_t count, const MeshSelectionGeometry::Viewport& viewport);

juce::Rectangle<int> marquee(juce::Point<float> start, juce::Point<float> current);
bool mergeSelection(std::vector<Vertex*>& selected, const std::vector<Vertex*>& affected, bool removing);

}
