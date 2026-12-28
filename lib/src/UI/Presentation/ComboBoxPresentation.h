#pragma once

#include <array>

#include "JuceHeader.h"

namespace ComboBoxPresentation {

struct Spec {
    bool indexed {};
    bool compactIndexed {};
    bool iconOnly {};
};

struct Frame {
    std::array<juce::Point<float>, 3> arrow;
    juce::Rectangle<int> outline;
    juce::Point<float> outlineTranslation { 0.5f, 0.5f };
    juce::Rectangle<int> textBounds;
    juce::Colour arrowInk { juce::Colour::greyLevel(0.5f) };
    float arrowOpacity { 0.75f };
    float outlineThickness { 1.f };
};

// Original AmaranthLookAndFeel combo geometry. Indexed Scratch selectors point
// right; icon/normal controls retain their original downward arrow and label rules.
Frame frame(int width, int height, Spec spec);
float defaultFontHeight(int height);
float textFontHeight(float originalFontHeight, Spec spec);
void paint(juce::Graphics& graphics, const Frame& frame, juce::Colour background, juce::Colour outline);

}
