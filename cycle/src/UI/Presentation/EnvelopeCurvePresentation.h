#pragma once

#include <optional>

#include <UI/Presentation/CurvePresentation.h>

#include "CurveViewportPresentation.h"


namespace EnvelopeCurvePresentation {

struct LoopPoints {
    float loopStart { -1.f };
    float sustain { -1.f };
};

struct DurationStyle {
    float height {};
    float topOffset {};
    float brightness {};
};

struct PathStyle {
    bool guidePathsApplicable {};
    bool speedPathsApplicable {};
};

PathStyle pathStyle();
CurveViewportPresentation viewport();
CurvePresentation::Section sourceSection(int sampleCount, int zeroIndex);

CurvePresentation::ColouredSegments colours(LoopPoints points, float terminalX, bool active, float sectionAlpha = 1.f);

// Null selects the original regular horizontal grid. Log levels retain log(30*x+1)/log(31),
// not Arithmetic::applyLogMapping's different tension/2pi mapping.
std::optional<ViewportGeometry::HorizontalGrid> horizontalGrid(bool logarithmic);
std::optional<ViewportPresentation::Fill> background(const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

float durationSeconds(float voiceLengthSecs, bool tempoSync, float scale, float effectiveScale, int beats = 4);
juce::String durationText(float seconds);
DurationStyle durationStyle(int pointSizeScale);
juce::Point<float> durationPosition(float worldX, const ViewportGeometry::Bounds& bounds,
                                    const ZoomRect& zoom, int pointSizeScale);

}
