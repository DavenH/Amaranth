#pragma once

#include <array>
#include <functional>

#include <UI/Presentation/ViewportPresentation.h>
#include <UI/Presentation/GuideCurveBackgroundPresentation.h>

class CommonGfx;

namespace CurvePanelDrawing {

struct Canvas {
    CommonGfx& gfx;
    int width {};
    int height {};
    std::function<int(float)> scaleX;
    std::function<int(float)> scaleY;
};

using GuideView = GuideCurveBackgroundPresentation::View;

struct WaveshaperBounds {
    std::array<ViewportPresentation::Fill, 4> masks;
    ViewportPresentation::Fill border;
};

// Pixel-space corners remain unsorted and unclamped. Masks and paddingLine precede
// the curves; border describes an outline, not a fill, drawn after the curves.
struct ImpulseResponseBounds {
    std::array<ViewportPresentation::Fill, 1> masks;
    ViewportPresentation::Line paddingLine;
    ViewportPresentation::Fill border;
};

ImpulseResponseBounds impulseResponseBounds(int height, float padding,
        const std::function<int(float)>& scaleX);
WaveshaperBounds waveshaperBounds(int width, int height, float padding,
        const std::function<int(float)>& scaleX, const std::function<int(float)>& scaleY);
void drawWaveshaperBounds(Canvas& canvas, float padding);
void drawGuideBackground(Canvas& canvas, const GuideView& view);
void drawImpulseResponseBackground(Canvas& canvas, float padding);
void drawImpulseResponseBounds(Canvas& canvas, float padding);

}
