#include <Curve/Mesh/MeshSurfaceCut.h>

#include "AxeOverlayPresentation.h"

namespace AxeOverlayPresentation {

bool Line::operator==(const Line& other) const {
    return start == other.start && end == other.end && colour == other.colour;
}

std::optional<Line> preview(bool axe, bool mouseOver, const Vertex2& centre, float radius) {
    if (!axe || !mouseOver) {
        return std::nullopt;
    }
    const auto segment = MeshSurfaceCut::verticalSegment(centre, radius);
    return Line { segment.end, segment.start, Color(1.f, 1.f, 1.f) };
}

Line project(const Line& line, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    return { { ViewportGeometry::scaleX(line.start.x, bounds, zoom),
               ViewportGeometry::scaleY(line.start.y, bounds, zoom) },
             { ViewportGeometry::scaleX(line.end.x, bounds, zoom),
               ViewportGeometry::scaleY(line.end.y, bounds, zoom) }, line.colour };
}

}
