#include <Binary/Gradients.h>

#include "SpectrogramPresentation.h"

namespace SpectrogramPresentation {
namespace {
    CurveViewportPresentation::Layers layers(const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
        CurveViewportPresentation::Layers result;
        result.foreground = ViewportPresentation::projectOutline(bounds, zoom);
        return result;
    }
}

Style style(float spectralMargin) {
    Style result;
    result.initialZoom.h = 0.95f;
    result.initialZoom.yMinimum = -spectralMargin;
    result.initialZoom.yMaximum = 1 + spectralMargin;
    return result;
}

CurveViewportPresentation viewport(float spectralMargin) {
    const auto facts = style(spectralMargin);
    CurveViewportPresentation result;
    result.title = facts.magnitudeTitle;
    result.nameCorner = facts.nameCorner;
    result.paddingLeft = facts.paddingLeft;
    result.paddingRight = facts.paddingRight;
    result.verticalPadding = facts.verticalPadding;
    result.grid = facts.grid;
    result.initialZoom = facts.initialZoom;
    result.haveHorizontalScrollbar = false;
    result.haveVerticalScrollbar = true;
    result.layers = layers;
    return result;
}

void readPalettes(ColorGradient& magnitude, ColorGradient& phase) {
    auto image = juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    magnitude.read(image, false, true);
    phase.read(image, false, true);
}

CurveColours curveColours(bool bipolar) {
    const Color yellow(0.85f, 0.68f, 0.23f);
    const Color blue(0.44f, 0.605f, 0.88f);
    return { yellow, bipolar ? blue : yellow };
}

std::optional<std::vector<float>> minorLines(Buffer<float> harmonicRamp) {
    constexpr int factor = 8;
    const int count = (harmonicRamp.size() - factor) / factor;
    if (count <= 0) {
        return std::nullopt;
    }
    std::vector<float> result(count);
    // SampleDown can emit an unexposed trailing value from a non-divisible
    // source. Bound it to the original visible prefix rather than overrunning
    // an exactly-sized owning vector; the published coordinates are unchanged.
    Buffer<float>(result.data(), count).downsampleFrom(harmonicRamp.section(factor, count * factor), factor);
    return result;
}

}
