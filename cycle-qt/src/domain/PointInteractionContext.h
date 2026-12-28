#pragma once

#include <Curve/Mesh/Vertex2.h>
#include <UI/Panels/PanelHostContext.h>
#include <UI/Presentation/ViewportGeometry.h>

namespace CycleQt {

// Literal input/viewport facts; original world conversion and hit policy stay in the editor.
struct PointInteractionContext {
    PanelPointerEvent pointer;
    ViewportGeometry::Bounds bounds;
    ZoomRect zoom;
    int minorX {};
    int minorY {};
    // Original snapping reads current modifiers independently of the event.
    juce::ModifierKeys snapModifiers;
};

inline Vertex2 pointWorldPosition(const PointInteractionContext& context, juce::Range<float> xLimits) {
    const auto pixel = context.pointer.localPosition.roundToInt();
    return { xLimits.clipValue(ViewportGeometry::invertX(pixel.x, context.bounds, context.zoom)),
             ViewportGeometry::invertY(pixel.y, context.bounds, context.zoom) };
}

}
