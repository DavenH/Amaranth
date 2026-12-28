#include <Array/ScopedAlloc.h>
#include <Array/VecOps.h>
#include <Binary/Gradients.h>
#include <UI/ColorGradient.h>
#include <UI/Panels/CurvePanelDrawing.h>
#include <Util/Arithmetic.h>

#include "IrModellerGraphicPresentation.h"
#include "IrModellerPresentation.h"

namespace IrModellerGraphicPresentation {
namespace {

const std::vector<Color>& originalPalette() {
    static const auto colors = [] {
        auto image = juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
        ColorGradient gradient;
        gradient.read(image, false, true);
        gradient.multiplyAlpha(0.4f);
        return gradient.getColours();
    }();
    return colors;
}

ScopedAlloc<float> reduceMagnitudes(Buffer<float> magnitudes) {
    ScopedAlloc<float> magsCopy(magnitudes.size());
    magnitudes.copyTo(magsCopy);
    if (magnitudes.size() <= 512) {
        return magsCopy;
    }

    ScopedAlloc<float> reducedMags(512);
    ScopedAlloc<float> accum(512);
    const int ratio = magnitudes.size() / reducedMags.size();
    Buffer<float> mags = magsCopy;
    Buffer<float> reduced = reducedMags;
    Buffer<float> a = accum;
    a.zero();
    for (int phase = 0; phase < ratio; ++phase) {
        reduced.downsampleFrom(mags, -1, phase);
        a.add(reduced);
    }
    a.mul(1 / float(ratio));
    return accum;
}

void prepareGradient(Buffer<float> magnitudes, int freqTension, Prepared& result) {
    auto mags = reduceMagnitudes(magnitudes);
    ScopedAlloc<Int16s> indices(mags.size());
    VecOps::roundDown(mags.clip(0.f, 1.f).mul(511.f), indices);

    result.gradientY.resize(mags.size());
    Buffer<float> yScale(result.gradientY.data(), int(result.gradientY.size()));
    yScale.ramp(0.f, 1.f / float(yScale.size() - 1));
    Arithmetic::applyLogMapping(yScale, freqTension);
    jassert(yScale[yScale.size() - 1] <= 1.f);

    const auto& palette = originalPalette();
    result.gradientColors.reserve(mags.size());
    for (int index = 0; index < mags.size(); ++index) {
        result.gradientColors.push_back(palette[indices[index]]);
    }
}

void prepareImpulse(Buffer<float> impulse, Prepared& result) {
    if (impulse.empty()) {
        return;
    }

    result.impulseX.resize(impulse.size());
    result.impulseY.resize(impulse.size());
    Buffer<float> x(result.impulseX.data(), int(result.impulseX.size()));
    Buffer<float> y(result.impulseY.data(), int(result.impulseY.size()));
    impulse.copyTo(y);
    Arithmetic::unpolarize(y);
    const float padding = IrModellerPresentation::style().domainPadding;
    x.ramp(padding, (1.f - padding) / float(impulse.size()));
}

}

std::shared_ptr<const Prepared> prepare(Buffer<float> magnitudes, Buffer<float> impulse, int freqTension) {
    if (magnitudes.empty()) {
        return nullptr;
    }

    auto result = std::make_shared<Prepared>();
    prepareGradient(magnitudes, freqTension, *result);
    prepareImpulse(impulse, *result);
    return result;
}

Frame project(const Prepared& prepared, ViewportGeometry::Bounds bounds, const ZoomRect& zoom) {
    Frame result;
    if (prepared.gradientY.empty()) {
        return result;
    }

    const auto style = IrModellerPresentation::style();
    const auto padding = CurvePanelDrawing::impulseResponseBounds(bounds.height, style.domainPadding,
            [&bounds, &zoom](float x) { return int(ViewportGeometry::scaleX(x, bounds, zoom)); });
    result.underlayMasks.assign(padding.masks.begin(), padding.masks.end());
    result.underlayLines = { padding.paddingLine };
    result.firstX = ViewportGeometry::scaleX(style.domainPadding, bounds, zoom);
    result.lastX = ViewportGeometry::scaleX(1.f, bounds, zoom);
    result.gradientY = prepared.gradientY;
    result.gradientColors = prepared.gradientColors;
    result.impulseX = prepared.impulseX;
    result.impulseY = prepared.impulseY;
    ViewportGeometry::scaleYNoZoom(Buffer<float>(result.gradientY.data(), int(result.gradientY.size())), bounds);
    if (!result.impulseX.empty()) {
        ViewportGeometry::scaleX(Buffer<float>(result.impulseX.data(), int(result.impulseX.size())), bounds, zoom);
        ViewportGeometry::scaleY(Buffer<float>(result.impulseY.data(), int(result.impulseY.size())), bounds, zoom);
    }
    result.strokeColor = style.impulseColour;
    return result;
}

}
