#pragma once

#include <optional>
#include <vector>

#include "Obj/Color.h"
#include "UI/Presentation/ViewportGeometry.h"

namespace ViewportPresentation {

inline constexpr int defaultPanelPadding = 3;

struct Fill {
    float x1 {};
    float y1 {};
    float x2 {};
    float y2 {};
    Color colour;
};

struct Line {
    float x1 {};
    float y1 {};
    float x2 {};
    float y2 {};
    Color colour;
};

struct Background {
    std::vector<Fill> fills;
    std::vector<Line> lines;
    std::vector<Fill> overlays;
};

struct Spec {
    ViewportGeometry::Bounds bounds;
    ZoomRect zoom;
    ViewportGeometry::GridSpec grid;
    juce::Rectangle<int> paintBounds;
    juce::Range<float> xLimits { 0.f, 1.f };
    juce::Range<float> yLimits { 0.f, 1.f };
    float minorBrightness { 0.085f };
    float majorBrightness { 0.14f };
    bool fillBackground { true };
};

Background background(const Spec& spec, ViewportGeometry::GridBuffers buffers);

struct Outline {
    Color maskColour { 0.1f };
    std::vector<Fill> masks;
    // Rectangle-outline arguments, not a fill. Legacy drawRect receives these with scale=true.
    std::optional<Fill> border;
};

Outline outline(const ViewportGeometry::Bounds& bounds);
// Translate the legacy scale=true border to pixels; retain masks in no-zoom pixel space.
Background projectOutline(const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

struct Layout {
    juce::Rectangle<int> plot;
    juce::Rectangle<int> horizontal;
    juce::Rectangle<int> vertical;
};

Layout layout(int width, int height, bool haveHorizontal = true, bool haveVertical = true, int scrollbarWidth = 8);

}
