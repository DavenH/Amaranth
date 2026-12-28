#pragma once

#include <array>

#include "JuceHeader.h"

namespace MidiKeyboardPresentation {

struct Layer {
    juce::Rectangle<int> destination;
    juce::Rectangle<int> source;
    float opacity { 1.0f };
};

struct Layers {
    std::array<Layer, 3> items;
    int count {};
};

juce::Range<float> keyPosition(int note, float keyWidth, bool vectorKeys = false);
juce::String noteName(int note);
Layers keyLayers(juce::Rectangle<float> area, bool black, bool down, bool over,
                 bool highlighted, bool inRange, int imageHeight);
std::array<juce::Point<float>, 3> scrollArrow(int width, int height, bool up);
juce::Colour scrollInk(bool over, bool down);
juce::Colour scrollBackground();

void drawKey(juce::Graphics&, const juce::Image&, juce::Rectangle<float> area,
             bool black, bool down, bool over, bool highlighted, bool inRange = false);
void drawScrollButton(juce::Graphics&, int width, int height, bool over, bool down, bool up);

}
