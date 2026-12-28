#include "ComboBoxPresentation.h"

namespace ComboBoxPresentation {

Frame frame(int width, int height, Spec spec) {
    Frame result;
    const bool compact = spec.iconOnly || width <= 32;
    const float arrowWidth = compact ? 5.f : 7.f;
    const float arrowHeight = compact ? 3.f : 4.f;
    const float centreX = spec.indexed ? width - 6.f : (compact ? width * 0.5f : width - 8.f);
    const float centreY = height * 0.5f + 1.f;
    if (spec.indexed) {
        result.arrow = {{ { centreX - arrowHeight * 0.5f, centreY - arrowWidth * 0.5f },
                          { centreX - arrowHeight * 0.5f, centreY + arrowWidth * 0.5f },
                          { centreX + arrowHeight * 0.5f, centreY } }};
    } else {
        result.arrow = {{ { centreX - arrowWidth * 0.5f, centreY - arrowHeight * 0.5f },
                          { centreX + arrowWidth * 0.5f, centreY - arrowHeight * 0.5f },
                          { centreX, centreY + arrowHeight * 0.5f } }};
    }
    result.outline = { 0, 0, width - 1, height - 1 };
    if (spec.indexed) {
        result.textBounds = { 1, 1, width - (spec.compactIndexed ? 7 : 10), height - 2 };
    } else if (spec.iconOnly || width <= 32) {
        result.textBounds = { 0, 2, 0, height - 2 };
    } else if (width < 80) {
        result.textBounds = { 1, 1, width - 14, height - 2 };
    } else {
        result.textBounds = { 1, 1, width + 3 - height, height - 2 };
    }
    return result;
}

float defaultFontHeight(int height) {
    // LookAndFeel_V2::getComboBoxFont, retaining its original float arithmetic.
    return juce::jmin(15.f, float(height) * 0.85f);
}

float textFontHeight(float originalFontHeight, Spec spec) {
    return spec.compactIndexed ? juce::jmin(12.f, originalFontHeight) : originalFontHeight;
}

void paint(juce::Graphics& graphics, const Frame& frame, juce::Colour background, juce::Colour outline) {
    graphics.fillAll(background);
    juce::Path arrow;
    arrow.addTriangle(frame.arrow[0], frame.arrow[1], frame.arrow[2]);
    graphics.setColour(frame.arrowInk);
    graphics.setOpacity(frame.arrowOpacity);
    graphics.fillPath(arrow);
    graphics.setOpacity(1.f);
    graphics.setColour(outline);
    juce::Path border;
    border.addRectangle(frame.outline);
    graphics.strokePath(border, juce::PathStrokeType(frame.outlineThickness),
            juce::AffineTransform::translation(frame.outlineTranslation));
}

}
