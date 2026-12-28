#pragma once

#include <optional>
#include <vector>

#include <Obj/Color.h>
#include <UI/ColorGradient.h>
#include <UI/Presentation/ColumnSurfacePresentation.h>

#include "CurveViewportPresentation.h"

namespace SpectrogramPresentation {

struct Style {
    ColumnSurfacePresentation::Style surface { true, false, false, 1.25f, 0.f, 4 };
    ZoomRect initialZoom;
    ViewportGeometry::GridSpec grid { 0.f, 0.f, 0.f, 0.f, true };
    int paddingLeft { ViewportPresentation::defaultPanelPadding };
    int paddingRight { ViewportPresentation::defaultPanelPadding };
    int verticalPadding { ViewportPresentation::defaultPanelPadding };
    float minorBrightness { 0.085f };
    float majorBrightness { 0.14f };
    juce::Point<float> nameCorner { -8.f, 5.f };
    const char* magnitudeTitle { "Magnitude Spectrogram" };
    const char* phaseTitle { "Phase Spectrogram" };
};

Style style(float spectralMargin);
CurveViewportPresentation viewport(float spectralMargin);

// Original burnt-aluminium image and ColorGradient::read(false, true), including
// its separate straight RGBA bytes and premultiplied BGRA float representation.
void readPalettes(ColorGradient& magnitude, ColorGradient& phase);

struct CurveColours {
    Color positive;
    Color negative;
};

// The caller owns magnitude/phase/layer-mode policy and supplies only bipolarity.
CurveColours curveColours(bool bipolar);

// Null means retain the previous minor grid, as Spectrum3D did when fewer than
// two groups of eight harmonics existed. No regular horizontal grid is invented.
std::optional<std::vector<float>> minorLines(Buffer<float> harmonicRamp);

}
