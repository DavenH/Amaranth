#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <vector>

#include "SurfaceOverlayPresentation.h"

class Curve;

namespace CurveGuideTagPresentation {

using Tag = SurfaceOverlayPresentation::Tag;
using TagMetrics = SurfaceOverlayPresentation::TagMetrics;

struct Anchor {
    Vertex2 point;
    Vertex2 transformPoint;
    std::array<int, Vertex::numElements> channels;
};

// Owning world facts only. No legacy cube pointers or curve transform arrays.
struct Prepared {
    std::vector<Anchor> anchors;
};

struct Frame {
    std::vector<Tag> tags;
};

struct Counts {
    std::size_t preparations {};
    std::size_t curveVisits {};
    std::size_t channelCopies {};
    std::size_t projections {};
    std::size_t anchorVisits {};
    std::size_t tagVisits {};
    std::size_t producedTags {};
};

Prepared prepare(const std::vector<Curve>& curves, const std::function<bool(VertCube*)>& cubeAdmitted = {},
                 Counts* work = nullptr);
Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
              const TagMetrics& metrics, Counts* work = nullptr);

}
