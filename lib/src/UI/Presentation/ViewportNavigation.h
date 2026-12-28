#pragma once

#include "ViewportGeometry.h"

namespace ViewportNavigation {

enum class WheelKind { None, Pan, ZoomIn, ZoomOut };

struct WheelAction {
    WheelKind kind { WheelKind::None };
    bool vertical {};
    float ratio {};
    double panFraction {};
};

WheelAction wheelAction(float deltaY, bool smooth, bool shift, bool vertical,
                        float ratio = ViewportGeometry::defaultZoomRatio);
float panStart(const ZoomRect& zoom, const WheelAction& action);

// Direct middle-drag navigation: invert local X after changing the width.
// Selection-cache and publication policy remain with the existing host.
void middleZoom(ZoomRect& zoom, const ViewportGeometry::Bounds& bounds, int localX,
                float previousWorldY, float currentWorldY);

}
