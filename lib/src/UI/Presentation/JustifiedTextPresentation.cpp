#include "JustifiedTextPresentation.h"

namespace JustifiedTextPresentation {

Style style(float brightness) {
    Style result;
    result.ink = juce::Colour::greyLevel(brightness);
    return result;
}

void paint(juce::Graphics& graphics, const juce::String& text, juce::Point<int> baseline,
           const juce::Font& font, const Style& style) {
    graphics.setFont(font);
    graphics.setColour(style.shadow);
    graphics.drawSingleLineText(text, baseline.x + style.shadowOffset.x, baseline.y + style.shadowOffset.y);
    graphics.setColour(style.ink);
    graphics.drawSingleLineText(text, baseline.x, baseline.y);
}

juce::Point<int> leftBaseline(const juce::Rectangle<int>& bounds) {
    return { bounds.getX(), bounds.getY() + 5 };
}

int captionBaselineY(const juce::Rectangle<int>& bounds) {
    return bounds.getY() + 4;
}

juce::Point<int> baseline(const juce::Rectangle<int>& bounds, int textWidth, bool above,
                          const std::optional<juce::Rectangle<int>>& parent) {
    juce::Point<int> result { bounds.getX() + (bounds.getWidth() - textWidth) / 2, captionBaselineY(bounds) };
    if (parent) {
        result.y = (above ? bounds.getY() - 5 : bounds.getBottom() + 8) + parent->getY();
        result.x += parent->getX();
    }
    return result;
}

}
