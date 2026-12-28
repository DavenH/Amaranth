#pragma once

#include "IconButtonPresentation.h"

namespace TwoStateButtonPresentation {

enum class ImageRole { First, Second };

struct Input {
    int width {};
    int height {};
    juce::Point<int> firstImageSize { IconButtonPresentation::cellSize, IconButtonPresentation::cellSize };
    juce::Point<int> secondImageSize { IconButtonPresentation::cellSize, IconButtonPresentation::cellSize };
    int state {};
};

struct Result {
    const ImageRole image;
    const juce::Rectangle<int> destination;
    const juce::Rectangle<int> source;
};

// State is an externally owned legacy fact: zero selects First, every other value selects Second.
// This body has no IconButton highlight/effect/power pass and does not override incoming opacity.
Result calculate(const Input& input);

}
