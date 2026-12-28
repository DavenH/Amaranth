#pragma once

#include "JuceHeader.h"

namespace SelectorPresentation {

inline constexpr int expandedSize = 36;

struct Frame {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> topArrow;
    juce::Rectangle<int> bottomArrow;
    // Original names retained; these rectangles are not click-step commands.
    juce::Rectangle<int> previousRegion;
    juce::Rectangle<int> nextRegion;
};

struct Labels {
    juce::String current;
    juce::String total;
    float currentHeight {};
    juce::Colour currentInk;
    juce::Point<int> currentBaseline;
    juce::Point<int> totalBaseline;
    float totalHeight { 7.4f };
    juce::Colour totalInk { juce::Colour::greyLevel(0.45f) };
};

juce::Point<int> arrowAtlasCell();
juce::Rectangle<int> topArrowSource();
juce::Rectangle<int> bottomArrowSource();
Frame frame(const juce::Rectangle<int>& bounds);
Labels labels(const juce::Rectangle<int>& bounds, int index, int count, int currentTextWidth);

}
