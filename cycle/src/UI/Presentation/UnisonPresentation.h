#pragma once

#include <vector>

#include "EffectKnobPresentation.h"

namespace UnisonPresentation {

inline constexpr int minTitleSize = 115;

struct ExtraRight {
    juce::Rectangle<int> remaining;
    juce::Rectangle<int> selector;
    juce::Rectangle<int> addRemove;
};

EffectKnobPresentation::Spec knob(int index, int rowWidth, int maxOrder, int maxDetune);
std::vector<int> parameterIds(bool group);
juce::Colour widthColour(bool group);
juce::Rectangle<int> modeBounds(juce::Rectangle<int>& extraTitle);
ExtraRight extraRight(juce::Rectangle<int> remaining, bool group);

}
