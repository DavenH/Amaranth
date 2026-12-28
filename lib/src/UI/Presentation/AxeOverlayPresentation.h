#pragma once

#include <optional>

#include "ViewportGeometry.h"
#include "../../Curve/Mesh/Vertex2.h"
#include "../../Obj/Color.h"

namespace AxeOverlayPresentation {

struct Line {
    Vertex2 start;
    Vertex2 end;
    Color colour;

    bool operator==(const Line& other) const;
    bool operator!=(const Line& other) const { return !(*this == other); }
};

// Original post-vertex world line, independent of selected/visible-point state.
std::optional<Line> preview(bool axe, bool mouseOver, const Vertex2& centre, float radius);
Line project(const Line& line, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

}
