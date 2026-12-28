#include <cmath>

#include <Util/NumberUtils.h>

#include "ViewportNavigation.h"
#include "ViewportGeometry.h"

namespace ViewportNavigation {

WheelAction wheelAction(float deltaY, bool smooth, bool shift, bool vertical, float ratio) {
    WheelAction result;
    result.vertical = vertical;
    if (shift) {
        result.kind = WheelKind::Pan;
        result.panFraction = 0.05 * (deltaY > 0 ? 1 : -1);
    } else if (deltaY != 0) {
        result.kind = deltaY > 0 ? WheelKind::ZoomIn : WheelKind::ZoomOut;
        result.ratio = smooth ? std::pow(ratio, 1.f / 3.f) : ratio;
    }
    return result;
}

float panStart(const ZoomRect& zoom, const WheelAction& action) {
    return float(zoom.x + zoom.w * action.panFraction);
}

void middleZoom(ZoomRect& zoom, const ViewportGeometry::Bounds& bounds, int localX,
                float previousWorldY, float currentWorldY) {
    const float ratio = 1 - 0.1f * (currentWorldY - previousWorldY);
    zoom.w *= ratio;
    NumberUtils::constrain(zoom.w, 0.001f, zoom.xMaximum);
    zoom.x = ViewportGeometry::invertX(localX, bounds, zoom) * (zoom.xMaximum - zoom.w);
    NumberUtils::constrain(zoom.x, 0.f, zoom.xMaximum - zoom.w);
}

}
