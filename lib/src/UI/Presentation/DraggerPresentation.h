#pragma once

#include <array>

#include "JuceHeader.h" // IWYU pragma: keep

namespace DraggerPresentation {

enum class Orientation { Stacked, SideBySide };

struct Fill {
    juce::Rectangle<int> bounds;
    juce::Colour colour;
};

// Owning component-local pixel geometry; clipping and input coordinates belong to the host.
struct Frame {
    Fill fill;
    juce::Rectangle<int> gripRect;
    juce::Colour gripColour;
    std::array<Fill, 50> stippleRects;
};

// Fixed 80-pixel grip and 25 stipple pairs, independent of component size: O(1), no allocations.
[[nodiscard]] Frame frame(int width, int height, Orientation orientation) noexcept;
[[nodiscard]] Frame frame(int width, int height, bool sideBySide) noexcept;
void paint(juce::Graphics& graphics, const Frame& frame);

}
