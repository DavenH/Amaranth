#pragma once

#include "JuceHeader.h"

namespace TickBoxPresentation {

struct Frame {
    juce::Rectangle<float> outline;
    juce::Rectangle<int> fill;
    juce::Colour ink { juce::Colour::greyLevel(0.64f) };
    float radius { 2.f };
    float thickness { 1.f };
};

// Original AmaranthLookAndFeel tick artwork from the toolkit-supplied tick bounds.
Frame frame(juce::Rectangle<float> bounds);

}
