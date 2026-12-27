#pragma once

#include <JuceHeader.h>

namespace Amaranth {

struct CompressorTransfer {
    juce::Rectangle<float> bounds;
    float threshold;
    float ratio;
    float makeup;

    juce::Point<float> point(float input, float output) const;
    juce::Point<float> knee() const;
    juce::Point<float> end() const;
    juce::Path response() const;
};

}
