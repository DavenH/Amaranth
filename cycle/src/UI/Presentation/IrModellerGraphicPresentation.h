#pragma once

#include <memory>
#include <vector>

#include <Array/Buffer.h>
#include <Obj/Color.h>
#include <UI/Presentation/ViewportPresentation.h>

namespace IrModellerGraphicPresentation {

// Owning preparation of the published graphic product, not an IR/FFT calculation.
// Gradient stops retain the original bottom-to-top order and straight RGBA colors:
// interpolate adjacent stops as CommonGL's quad strip does, rather than drawing flat bands.
struct Prepared {
    std::vector<float> gradientY;
    std::vector<Color> gradientColors;
    std::vector<float> impulseX;
    std::vector<float> impulseY;
};

struct Frame {
    // Draw in order: masks, padding lines, gradient, prepared impulse. The authored
    // curve, sample overlay and static post-border retain their separate later passes.
    std::vector<ViewportPresentation::Fill> underlayMasks;
    std::vector<ViewportPresentation::Line> underlayLines;
    float firstX {};
    float lastX {};
    std::vector<float> gradientY;
    std::vector<Color> gradientColors;
    std::vector<float> impulseX;
    std::vector<float> impulseY;
    Color strokeColor;
    float strokeWidth { 1.5f };
};

// Empty magnitudes return null, matching preDraw's guard. Inputs are copied and
// never modified. Native consumers cache by graphicProduct identity on the control
// thread; legacy preDraw may prepare per draw without a new cache/lifecycle policy.
std::shared_ptr<const Prepared> prepare(Buffer<float> magnitudes, Buffer<float> impulse, int freqTension);

// Prepared gradientY is normalized/log-mapped and impulseX/Y are world coordinates.
// Frame coordinates are pixels: gradient Y ignores zoom; both impulse axes use it.
// No clipping, sorting, palette conversion or sample/resource preparation occurs here.
Frame project(const Prepared& prepared, ViewportGeometry::Bounds bounds, const ZoomRect& zoom);

}
