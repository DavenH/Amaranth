#include "WaveformPresentation.h"

#include "../../Util/CycleEnums.h"

namespace WaveformPresentation {
namespace {
    CurveViewportPresentation::Layers layers(const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
        const auto bands = amplitudeBands(bounds, zoom);
        CurveViewportPresentation::Layers result;
        result.underlayFills.assign(bands.begin(), bands.end());
        return result;
    }
}

Style style() {
    return {};
}

bool scratchApplicable(int viewStage) {
    return viewStage >= ViewStages::PostEnvelopes;
}

CurveViewportPresentation curve() {
    const auto facts = style();
    CurveViewportPresentation result;
    result.bipolar = facts.bipolar;
    result.colourA = facts.colourA;
    result.colourB = facts.colourB;
    result.title = facts.title;
    result.nameCorner = { -10.f, 5.f };
    result.grid = facts.grid;
    result.layers = layers;
    return result;
}

std::array<ViewportPresentation::Fill, 2> amplitudeBands(
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    const float left = ViewportGeometry::scaleX(0.f, bounds, zoom);
    const float right = ViewportGeometry::scaleX(1.f, bounds, zoom);
    const Color colour(0.28f, 0.28f, 0.32f, 0.2f);
    return {{
        { left, ViewportGeometry::scaleY(0.f, bounds, zoom),
          right, ViewportGeometry::scaleY(0.25f, bounds, zoom), colour },
        { left, ViewportGeometry::scaleY(0.75f, bounds, zoom),
          right, ViewportGeometry::scaleY(1.f, bounds, zoom), colour }
    }};
}

}
