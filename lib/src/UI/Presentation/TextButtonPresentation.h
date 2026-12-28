#pragma once

#include "JuceHeader.h"

namespace TextButtonPresentation {

struct Frame {
    juce::Rectangle<int> fill;
    juce::Colour background;
    juce::Colour innerInk;
    juce::Colour outerInk { juce::Colours::black };
    juce::Path inner;
    juce::Path outer;
    juce::AffineTransform strokeTransform { juce::AffineTransform::translation(-0.5f, -0.5f) };
    float thickness { 1.f };
};

struct Text {
    juce::Rectangle<int> bounds;
    juce::Colour ink;
    float height { 16.f };
    float minimumScale {};
};

Frame frame(int width, int height, bool hovered, bool inactive, bool focused);
Text text(int width, int height, bool enabled);
void paint(juce::Graphics& graphics, const Frame& frame);
void paintText(juce::Graphics& graphics, const Text& style, const juce::String& caption);

}
