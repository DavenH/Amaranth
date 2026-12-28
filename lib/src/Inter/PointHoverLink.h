#pragma once

#include <optional>

#include "../Curve/Mesh/Vertex2.h"

// Original opposite-panel hover eligibility and coordinate translation only.
// Hosts retain admission, locating, repaint, and callback lifetime boundaries.
namespace PointHoverLink {

enum class Direction { SurfaceToCurve, CurveToSurface };

bool shouldLink(bool changed, bool hoverOnly);
std::optional<Vertex2> oppositePointer(Direction direction, bool changed, bool hoverOnly,
        const Vertex2& pointer, const Vertex2& previousOpposite, float primaryPosition);

}
