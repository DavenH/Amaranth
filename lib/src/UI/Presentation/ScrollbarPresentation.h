#pragma once

#include "JuceHeader.h"

namespace ScrollbarPresentation {

struct Frame {
    juce::Rectangle<float> slot;
    juce::Rectangle<float> thumb;
    juce::Colour slotColour;
    juce::Colour thumbColour;
    juce::Colour outlineColour;
};

Frame frame(juce::Rectangle<int> bounds, bool vertical, int thumbStart, int thumbSize);
void draw(juce::Graphics& graphics, const Frame& frame);

}
