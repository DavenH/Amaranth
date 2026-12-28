#pragma once

#include <array>

#include <UI/Presentation/ViewportPresentation.h>

#include "CurveViewportPresentation.h"

namespace WaveformPresentation {

struct Style {
    bool bipolar { true };
    bool guidePathsApplicable { true };
    bool speedPathsApplicable { true };
    Color colourA { 0.8f, 0.8f, 0.9f, 0.6f };
    Color colourB { 0.8f, 0.8f, 0.9f, 0.6f };
    const char* title { "waveshape editor" };
    ViewportGeometry::GridSpec grid;
};

Style style();
bool scratchApplicable(int viewStage);
CurveViewportPresentation curve();
std::array<ViewportPresentation::Fill, 2> amplitudeBands(
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

}
