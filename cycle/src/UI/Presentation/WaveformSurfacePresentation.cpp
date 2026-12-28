#include <UI/Panels/ScalarSurfaceMaterial.h>

#include "WaveformSurfacePresentation.h"
#include "../../Util/CycleEnums.h"

namespace WaveformSurfacePresentation {
namespace {
    CurveViewportPresentation::Layers outline(const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
        CurveViewportPresentation::Layers result;
        result.foreground = ViewportPresentation::projectOutline(bounds, zoom);
        return result;
    }
}

Style style() {
    Style result;
    result.zoomAnchors.centre = false;
    return result;
}

CurveViewportPresentation viewport() {
    const auto facts = style();
    CurveViewportPresentation result;
    result.title = facts.title;
    result.nameCorner = facts.nameCorner;
    result.paddingLeft = facts.paddingLeft;
    result.paddingRight = facts.paddingRight;
    result.verticalPadding = facts.verticalPadding;
    result.grid = facts.grid;
    result.initialZoom = facts.initialZoom;
    result.zoomAnchors = facts.zoomAnchors;
    result.haveHorizontalScrollbar = facts.haveHorizontalScrollbar;
    result.haveVerticalScrollbar = facts.haveVerticalScrollbar;
    result.layers = outline;
    return result;
}

bool shouldDrawGrid(int viewStage, int activeTimeLayers) {
    return viewStage >= ViewStages::PostSpectrum || activeTimeLayers > 0;
}

void readPalette(ColorGradient& gradient, int savedStyle) {
    const auto material = ScalarSurfaceMaterial::forTimeStyle(
            ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(savedStyle));
    auto image = ScalarSurfaceMaterialEvaluator::createGradientImage(material);
    gradient.read(image, true, false);
}

}
