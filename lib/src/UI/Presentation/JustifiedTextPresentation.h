#pragma once

#include <optional>

#include "JuceHeader.h"

namespace JustifiedTextPresentation {

inline constexpr float captionHeight = 7.4f;

struct Style {
    juce::Colour shadow { juce::Colour::greyLevel(0.04f) };
    juce::Colour ink;
    juce::Point<int> shadowOffset { 1, 1 };
};

Style style(float brightness = 0.65f);
void paint(juce::Graphics& graphics, const juce::String& text, juce::Point<int> baseline,
           const juce::Font& font, const Style& style);
// Original DynamicLabel left anchor and MiscGraphics caption baseline.
juce::Point<int> leftBaseline(const juce::Rectangle<int>& bounds);
int captionBaselineY(const juce::Rectangle<int>& bounds);
// Glyph measurement belongs to the caller.
juce::Point<int> baseline(const juce::Rectangle<int>& bounds, int textWidth, bool above,
                          const std::optional<juce::Rectangle<int>>& parent = {});

}
