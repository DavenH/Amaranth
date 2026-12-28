#include "PointHoverLink.h"

namespace PointHoverLink {

bool shouldLink(bool changed, bool hoverOnly) { return changed && !hoverOnly; }

std::optional<Vertex2> oppositePointer(Direction direction, bool changed, bool hoverOnly,
        const Vertex2& pointer, const Vertex2& previousOpposite, float primaryPosition) {
    if (!shouldLink(changed, hoverOnly)) {
        return std::nullopt;
    }
    Vertex2 result = previousOpposite;
    if (direction == Direction::SurfaceToCurve) {
        result.x = pointer.y;
    } else {
        result.x = primaryPosition;
        result.y = pointer.x;
    }
    return result;
}

}
