#pragma once

#include <UI/ColorGradient.h>
#include <UI/Presentation/ColumnSurfacePresentation.h>

#include "CurveViewportPresentation.h"

namespace WaveformSurfacePresentation {

struct Style {
    const char* title { "Waveform Surface" };
    juce::Point<float> nameCorner { -8.f, 5.f };
    int paddingLeft { ViewportPresentation::defaultPanelPadding };
    int paddingRight { ViewportPresentation::defaultPanelPadding };
    int verticalPadding { ViewportPresentation::defaultPanelPadding };
    ZoomRect initialZoom;
    ViewportGeometry::ZoomAnchors zoomAnchors;
    ViewportGeometry::GridSpec grid { 0.f, 0.f, 0.f, 0.f, true };
    ColumnSurfacePresentation::Style surface { false, false, false, 1.f, 0.5f, 3 };
    bool haveHorizontalScrollbar { true };
    bool haveVerticalScrollbar { true };
};

Style style();
CurveViewportPresentation viewport();
bool shouldDrawGrid(int viewStage, int activeTimeLayers);

// C1's material-generated palette and opaque RGB ColorGradient conversion.
// Only the genuine ragged strip path needs this palette; scalar surfaces use floats.
void readPalette(ColorGradient& gradient, int savedStyle);

}
