#pragma once

#include <JuceHeader.h>

namespace Amaranth {

inline void paintButtonBackground(juce::Graphics& g, juce::Button& button, bool isMouseOverButton) {
    using namespace juce;
    const auto fr = button.getLocalBounds().withTrimmedLeft(1).withTrimmedTop(1);
    const bool isInactive = button.getProperties().contains("inactive");
    const auto hover = isInactive ? Colour::greyLevel(0.17f) : Colour(0xff200a15);
    g.setColour(isMouseOverButton ? hover : Colour::greyLevel(0.13f));
    g.fillRect(fr);

    g.setColour(Colour::greyLevel(!isInactive && button.hasKeyboardFocus(true) ? 0.8f : 0.4f));

    Path path;
    path.addRoundedRectangle(fr.reduced(1).toFloat(), 1.f);
    g.strokePath(path, PathStrokeType(1.f),
                 AffineTransform::translation(-0.5f, -0.5f));

    g.setColour(Colours::black);
    Path path2;
    path2.addRoundedRectangle(fr.toFloat(), 1.f);
    g.strokePath(path2, PathStrokeType(1.f), AffineTransform::translation(-0.5f, -0.5f));
}

inline void paintButtonText(juce::Graphics& g, juce::TextButton& button) {
    using namespace juce;
    g.setFont(Font(FontOptions(16)));
    g.setColour(button.isEnabled() ? Colours::lightgrey : Colours::grey);
    g.drawFittedText(button.getButtonText(), 0, 0, button.getWidth(),
                     button.getHeight(), Justification::centred, 1);
}

}
