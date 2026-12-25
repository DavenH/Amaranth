#pragma once

#include <JuceHeader.h>

namespace Amaranth {

struct VectorKeyPalette {
    juce::Colour naturalTop { 0xffb8b8b8 };
    juce::Colour naturalBottom { 0xff484848 };
    juce::Colour accidentalTop { 0xff707070 };
    juce::Colour accidentalBottom { 0xff202020 };
    juce::Colour pressedTop { 0xffb7642f };
    juce::Colour pressedBottom { 0xff4f210d };
    juce::Colour highlightedTop { 0xff4f89aa };
    juce::Colour highlightedBottom { 0xff18384a };
};

inline const VectorKeyPalette performanceKeys { juce::Colour(0xff465361), juce::Colour(0xff232c36),
            juce::Colour(0xff171f28), juce::Colour(0xff080e15),
            juce::Colour(0xff3296b5), juce::Colour(0xff12445e),
            juce::Colour(0xff27627d), juce::Colour(0xff142d40) };

inline void paintVectorKey(juce::Graphics& g, juce::Rectangle<float> area,
        const VectorKeyPalette& vectorKeyPalette, bool blackKey, bool isDown, bool isHighlighted) {
    using namespace juce;
    const bool accented = isDown || isHighlighted;
    const Colour top = accented
        ? (isDown ? vectorKeyPalette.pressedTop : vectorKeyPalette.highlightedTop)
        : (blackKey ? vectorKeyPalette.accidentalTop : vectorKeyPalette.naturalTop);
    const Colour bottom = accented
        ? (isDown ? vectorKeyPalette.pressedBottom : vectorKeyPalette.highlightedBottom)
        : (blackKey ? vectorKeyPalette.accidentalBottom : vectorKeyPalette.naturalBottom);

    const float corner = blackKey ? jmin(2.5f, area.getWidth() * 0.18f) : 1.0f;
    Path key;
    key.addRoundedRectangle(area.reduced(0.5f), corner);

    ColourGradient fill(top, area.getCentreX(), area.getY(),
        bottom, area.getCentreX(), area.getBottom(), false);
    fill.addColour(0.78, bottom.interpolatedWith(Colours::black, 0.18f));
    g.setGradientFill(fill);
    g.fillPath(key);

    g.setColour(Colours::black.withAlpha(0.9f));
    g.strokePath(key, PathStrokeType(1.0f));

    const Rectangle<float> highlight = area.reduced(1.5f).removeFromLeft(
        jmax(1.0f, area.getWidth() * 0.12f));
    g.setColour(Colours::white.withAlpha(blackKey ? 0.18f : 0.10f));
    g.fillRoundedRectangle(highlight, corner * 0.5f);
}

}
