#include "TextButtonPresentation.h"

namespace TextButtonPresentation {

Frame frame(int width, int height, bool hovered, bool inactive, bool focused) {
    Frame result;
    result.fill = { 1, 1, width - 1, height - 1 };
    result.background = hovered ? (inactive ? juce::Colour::greyLevel(0.17f) : juce::Colour(0xff200a15))
            : juce::Colour::greyLevel(0.13f);
    result.innerInk = juce::Colour::greyLevel(!inactive && focused ? 0.8f : 0.4f);
    result.inner.addRoundedRectangle(result.fill.expanded(-1, -1).toFloat(), 1.f);
    result.outer.addRoundedRectangle(result.fill.toFloat(), 1.f);
    return result;
}

Text text(int width, int height, bool enabled) {
    Text result;
    result.bounds = { 0, 0, width, height };
    result.ink = enabled ? juce::Colours::lightgrey : juce::Colours::grey;
    result.minimumScale = juce::Font::getDefaultMinimumHorizontalScaleFactor();
    return result;
}

void paint(juce::Graphics& graphics, const Frame& frame) {
    graphics.setColour(frame.background);
    graphics.fillRect(frame.fill);
    graphics.setColour(frame.innerInk);
    graphics.strokePath(frame.inner, juce::PathStrokeType(frame.thickness), frame.strokeTransform);
    graphics.setColour(frame.outerInk);
    graphics.strokePath(frame.outer, juce::PathStrokeType(frame.thickness), frame.strokeTransform);
}

void paintText(juce::Graphics& graphics, const Text& style, const juce::String& caption) {
    graphics.setFont(juce::Font(juce::FontOptions(style.height)));
    graphics.setColour(style.ink);
    graphics.drawFittedText(caption, style.bounds, juce::Justification::centred, 1);
}

}
