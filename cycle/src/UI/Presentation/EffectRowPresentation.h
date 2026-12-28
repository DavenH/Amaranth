#pragma once

#include "JuceHeader.h"

namespace EffectRowPresentation {

struct Frame {
    juce::Rectangle<int> remaining;
    juce::Rectangle<int> title;
    juce::Rectangle<int> enable;
    juce::Rectangle<int> extraTitle;
};

struct KnobLayout {
    juce::Rectangle<int> remaining;
    int size;
    int spacing;

    juce::Rectangle<int> next();
};

struct Backdrop {
    juce::Rectangle<int> bounds;
    juce::Point<float> centre;
    juce::Point<float> edge;
    juce::Colour inner;
    juce::Colour outer;
    bool radial;
};

struct NameText {
    juce::Point<int> baseline;
    juce::Point<int> shadowOffset;
    juce::Colour ink;
    juce::Colour shadowInk;
    float fontHeight;
};

struct TitleStyle {
    float fontHeight;
    int fontStyle;
    float saturation;
    float brightness;
    juce::Point<float> insetOffset;

    juce::Colour brightInk() const;
    juce::Colour dimInk() const;
};

// Advances are truncated original font widths, not rounded pixel sizes.
Frame frame(int width, int height, int titleAdvance, int minTitleSize);
// The caller applies extra-right elements first; count must be positive.
KnobLayout knobLayout(juce::Rectangle<int> remaining, int rowWidth, int rowHeight, int count);
Backdrop backdrop(int width, int height);
NameText knobName(juce::Rectangle<int> bounds, int textAdvance);
TitleStyle titleStyle();

}
