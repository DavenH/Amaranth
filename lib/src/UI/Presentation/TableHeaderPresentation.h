#pragma once

#include <array>

#include "JuceHeader.h"

namespace TableHeaderPresentation {

struct Column {
    juce::String title;
    juce::Rectangle<int> fill;
    juce::Colour background;
    juce::Colour arrowInk;
    juce::Colour textInk;
    juce::Colour shadowInk;
    juce::Point<int> baseline;
    std::array<juce::Point<float>, 3> arrow;
    float fontHeight {};
    bool sorted {};
};

juce::Colour background();
Column column(const juce::String& title, int width, int height,
              bool hovered, bool pressed, bool sorted, bool ascending);
void paintColumn(juce::Graphics& graphics, const Column& column);

}
