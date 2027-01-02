#pragma once

#include <juce_graphics/juce_graphics.h>

namespace Amaranth {

inline juce::FontOptions avenirNextOptions(const juce::String& style, int fallback = juce::Font::plain) {
    static const auto styles = juce::Font::findAllTypefaceStyles("Avenir Next");
    return styles.contains(style) ? juce::FontOptions("Avenir Next", style, 14.f)
                                 : juce::FontOptions(14.f, fallback);
}

inline juce::Font regularFont(float height) {
    static const auto options = avenirNextOptions("Regular");
    return options.withHeight(height);
}

inline juce::Font mediumFont(float height) {
    static const auto options = avenirNextOptions("Medium");
    return options.withHeight(height);
}

inline juce::Font headingFont(float height) {
    static const auto options = avenirNextOptions("Demi Bold", juce::Font::bold);
    return options.withHeight(height);
}

}
