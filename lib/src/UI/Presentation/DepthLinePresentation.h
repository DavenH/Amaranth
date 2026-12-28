#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <vector>

#include "LinePathPreparation.h"
#include "PointOverlayPresentation.h"
#include "ViewportGeometry.h"
#include "../../Array/ScopedAlloc.h"
#include "../../Obj/ColorPoint.h"

namespace DepthLinePresentation {

inline constexpr int dimensionCount = Vertex::Blue + 1;

struct Visibility {
    std::array<bool, dimensionCount> lines { true, true, true, true, true };
    std::array<bool, dimensionCount> points { true, true, true, true, true };
};

std::array<Color, dimensionCount> colours();

enum class Kind { Ordinary, Deformed };

struct Line {
    Kind kind { Kind::Ordinary };
    PointOverlayPresentation::Points positions;
    Vertex2 first;
    Vertex2 last;
    Color colour;
    float pixelOffset {};
};

struct Endpoint {
    Vertex2 position;
    Color colour;
};

// Only owning world coordinates and literal render facts survive preparation.
struct Prepared {
    std::vector<Line> lines;
    std::vector<Endpoint> points;
};

class Builder final {
public:
    struct Counts {
        std::size_t preparations {};
        std::size_t lineVisits {};
        std::size_t deformedLines {};
        std::size_t producedPathPoints {};
        std::size_t copiedPathPoints {};
    };

    Prepared prepare(const std::vector<ColorPoint>& points, const LinePathPreparation::Context& context,
                     const LinePathPreparation::Resources& resources, bool haveSpeed,
                     const Visibility& visibility = {}, const std::function<bool(VertCube*)>& cubeAdmitted = {});
    const Counts& counts() const { return work; }

private:
    ScopedAlloc<float> x;
    ScopedAlloc<float> y;
    ScopedAlloc<float> ramp;
    Counts work;
};

enum class Primitive { Strip, Line, Gradient };

struct Stroke {
    Primitive primitive { Primitive::Line };
    PointOverlayPresentation::Points positions;
    Color firstColour;
    Color lastColour;
};

struct Frame {
    std::vector<Stroke> strokes;
    std::vector<Endpoint> points;
    float lineWidth { 1.f };
    float pointDiameter { 2.f };
};

// Dense strips use the original Buffer projection. Ordinary gradient positions,
// connectors and endpoints retain their original scalar projection operation order.
// Only ordinary gradient positions receive their stored screen-pixel offset.
Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
              const ZoomRect& zoom, float pointDiameter);

}
