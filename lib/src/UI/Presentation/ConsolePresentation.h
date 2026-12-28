#pragma once

#include <vector>

#include "JuceHeader.h"
#include "ConsoleState.h"

namespace ConsolePresentation {

struct ImagePart {
    juce::Rectangle<int> destination;
    juce::Rectangle<int> source;
};

struct Frame {
    juce::Rectangle<int> message;
    juce::Rectangle<int> keys;
    juce::Line<float> divider;
    std::vector<ImagePart> mouseParts;
    juce::Colour background;
    juce::Colour messageInk;
    juce::Colour keysInk;
    juce::Colour dividerInk;
    float fontHeight { 15.f };
    float mouseOpacity { 0.3f };
};

Frame frame(int width, int height, const ConsoleState::Snapshot& snapshot, bool plugin = false);
void draw(juce::Graphics& graphics, const juce::Image& mouseparts, const ConsoleState::Snapshot& snapshot,
          int width, int height, bool plugin = false);

}
