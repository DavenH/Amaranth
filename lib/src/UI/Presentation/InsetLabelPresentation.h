#pragma once

#include "JuceHeader.h"

namespace InsetLabelPresentation {

inline constexpr float fontHeight = 15.f;

struct Style {
    juce::Colour bright { juce::Colour::greyLevel(0.28f) };
    juce::Colour dim { juce::Colours::black };
    juce::Point<float> offset { -0.8f, -0.8f };
};

Style defaultStyle();
Style coloured(float saturation, float brightness, juce::Point<float> offset);
// GlyphArrangement::justifyGlyphs centres baseline-zero glyph bounds using font height/ascent.
// Native metrics retain that placement without reusing JUCE glyph rasterization.
juce::Point<float> centredBaseline(juce::Rectangle<int> bounds, float advance, float height, float ascent);
void paint(juce::Graphics& graphics, juce::Rectangle<int> bounds, const juce::String& text,
           const Style& style, const juce::Font& font);

}
