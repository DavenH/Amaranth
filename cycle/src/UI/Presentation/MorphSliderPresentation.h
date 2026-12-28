#pragma once

#include <UI/Presentation/HSliderPresentation.h>

namespace MorphSliderPresentation {

struct Overlay {
    juce::Rectangle<int> bounds;
    juce::Point<int> eyePosition;
    juce::Colour ink;
};

Overlay overlay(const HSliderPresentation::Input& slider, float depth,
                juce::Point<int> eyeSize = { 24, 24 });

// Positive width is the original pointer-mapping precondition. No upper clamp.
float depthFromPointer(float x, float width, double value);

}
