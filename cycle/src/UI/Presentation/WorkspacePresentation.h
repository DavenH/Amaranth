#pragma once

#include <array>
#include <optional>
#include <vector>

#include <UI/Layout/PanelSplitGeometry.h>

#include "JuceHeader.h" // IWYU pragma: keep
#include "../Layout/CycleLayout.h"

namespace WorkspacePresentation {

struct RectStroke {
    juce::Rectangle<float> bounds;
    juce::Colour colour;
    float thickness = 1.f;
};

// A request to the existing MiscGraphics::drawCorneredRectangle, not a native corner path.
struct FocusDecoration {
    juce::Rectangle<int> bounds;
    juce::Colour colour;
    int cornerSize = 2;
};

// Owning numeric paint data; no component, layout owner or borrowed bounds survive here.
struct Frame {
    std::vector<RectStroke> strokes;
    std::optional<FocusDecoration> focus;
};

// Canonical initial membership only: MainPanel retains its existing toggle-set policy.
// Other callers resolve keys against their active layout and omit absent placements.
[[nodiscard]] const std::array<CycleLayout::Region, 21>& outlinedRegions() noexcept;

// Preserves input order and signed dimensions; only zero width suppresses outline strokes.
// Focus is an explicit fact from the caller, independent of outline membership or visibility.
[[nodiscard]] Frame frame(
        const std::vector<PanelSplitGeometry::Rect>& regions,
        std::optional<PanelSplitGeometry::Rect> focus = std::nullopt);

}
