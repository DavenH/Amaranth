#pragma once

#include <juce_graphics/juce_graphics.h>

namespace Amaranth {

inline juce::Font headingFont(float height) {
    static const bool available = juce::Font::findAllTypefaceStyles("Avenir Next").contains("Demi Bold");
    return available ? juce::FontOptions("Avenir Next", "Demi Bold", height)
                     : juce::FontOptions(height, juce::Font::bold);
}

}
