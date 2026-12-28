#include <Binary/Gradients.h>
#include <Curve/Mesh/Vertex.h>

#include "EnvelopeSurfacePresentation.h"

namespace EnvelopeSurfacePresentation {
namespace {

CurveViewportPresentation::Layers outline(const ViewportGeometry::Bounds& bounds,
        const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
    CurveViewportPresentation::Layers result;
    result.foreground = ViewportPresentation::projectOutline(bounds, zoom);
    return result;
}

}

const char* title() { return "Envelopes 3D"; }

Dimensions dimensions(int primary) {
    return { primary, Vertex::Phase, primary == Vertex::Red ? Vertex::Blue : Vertex::Red };
}

CurveViewportPresentation viewport() {
    CurveViewportPresentation result;
    result.title = title();
    result.nameCorner = { -8.f, 5.f };
    result.paddingLeft = ViewportPresentation::defaultPanelPadding;
    result.paddingRight = ViewportPresentation::defaultPanelPadding;
    result.verticalPadding = ViewportPresentation::defaultPanelPadding;
    result.grid = { 0.f, 0.f, 0.f, 0.f, true };
    result.layers = outline;
    return result;
}

ColumnSurfacePresentation::Style surfaceStyle() {
    return { false, false, false, 1.f, 0.5f, 3 };
}

void readPalette(ColorGradient& gradient) {
    auto image = juce::PNGImageFormat::loadFrom(Gradients::blue_png, Gradients::blue_pngSize);
    gradient.read(image);
}

}
