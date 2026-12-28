#pragma once

#include <array>

#include "JuceHeader.h"

namespace TextEditorPresentation {

struct Colours {
    juce::Colour background;
    juce::Colour text;
    juce::Colour selection;
    juce::Colour selectedText;
    juce::Colour caret;
    juce::Colour outline;
    juce::Colour focusedOutline;
    juce::Colour shadow;
};

Colours defaultColours();

struct Fill {
    juce::Rectangle<int> bounds;
    juce::Colour ink;
};

struct Outline {
    bool enabled {};
    std::array<Fill, 16> fills;
};

// Original Amaranth text-editor border followed by the SDK's three-pixel bevel.
// Callers supply resolved component colours, retaining per-editor overrides.
Outline outline(int width, int height, bool enabled, bool focused, bool readOnly,
                juce::Colour normalInk, juce::Colour focusedInk, juce::Colour shadowInk);
void paintOutline(juce::Graphics& graphics, const Outline& outline);

}
