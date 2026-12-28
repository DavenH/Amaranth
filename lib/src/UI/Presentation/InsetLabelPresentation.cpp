#include "InsetLabelPresentation.h"

namespace InsetLabelPresentation {

Style defaultStyle() {
    Style result;
  #ifdef JUCE_MAC
    result.offset -= juce::Point<float>(0.2f, 0.2f);
  #endif
    return result;
}

Style coloured(float saturation, float brightness, juce::Point<float> offset) {
    return { juce::Colour::fromHSV(0.6f, saturation, brightness, 1.f),
             juce::Colour::fromHSV(0.6f, saturation, 0.f, 1.f), offset };
}

juce::Point<float> centredBaseline(juce::Rectangle<int> bounds, float advance, float height, float ascent) {
    return { float(bounds.getX()) + (float(bounds.getWidth()) - advance) * 0.5f,
             float(bounds.getY()) + (float(bounds.getHeight()) - height) * 0.5f + ascent };
}

void paint(juce::Graphics& graphics, juce::Rectangle<int> bounds, const juce::String& text,
           const Style& style, const juce::Font& font) {
    graphics.setFont(font);
    const juce::Graphics::ScopedSaveState saved(graphics);
    graphics.setColour(style.bright);
    graphics.drawText(text, bounds, juce::Justification::centred, false);
    graphics.addTransform(juce::AffineTransform::translation(style.offset));
    graphics.setColour(style.dim);
    graphics.drawText(text, bounds, juce::Justification::centred, false);
}

}
