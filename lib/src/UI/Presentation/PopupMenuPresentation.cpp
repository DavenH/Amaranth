#include <UI/MiscGraphics.h>

#include "PopupMenuPresentation.h"

namespace PopupMenuPresentation {

Callout callout(const juce::Path& outline) {
    Callout result;
    result.outline = outline;
    return result;
}

void paintCallout(juce::Graphics& graphics, const Callout& frame) {
    graphics.setColour(frame.fill);
    graphics.fillPath(frame.outline);
    graphics.setColour(frame.ink);
    graphics.strokePath(frame.outline, juce::PathStrokeType(frame.thickness));
}

namespace {

class FontQuery final : public juce::LookAndFeel_V2 {
public:
    explicit FontQuery(const juce::Font& font) : font(font) {}
    juce::Font getPopupMenuFont() override { return font; }

private:
    const juce::Font& font;
};

}

juce::Point<int> idealSize(const juce::String& text, bool separator, int standardHeight, const juce::Font& font) {
    FontQuery query(font);
    juce::Point<int> result;
    query.getIdealPopupMenuItemSize(text, separator, standardHeight, result.x, result.y);
    return result;
}

Background background(int width, int height, bool horizontal) {
    Background result;
    result.bounds = { 0, 0, width, height };
    result.fill = juce::Colours::black;
    result.stripe = juce::Colour::greyLevel(0.06f);
    result.border = juce::ColourGradient(juce::Colours::darkgrey, horizontal ? width : 0,
            horizontal ? 0 : height, juce::Colour::greyLevel(0.08f), 0, 0, false);
    return result;
}

juce::Path tickShape(float height) {
    const float half = height * 0.5f;
    const float width = half * 0.3f;
    juce::Path path;
    path.addEllipse(height, height * 0.7, width * 2, width * 2);
    return path;
}

Row row(const juce::Rectangle<int>& area, bool separator, bool active, bool highlighted,
        bool ticked, bool hasSubMenu, bool hasImage, const juce::Font& font,
        juce::Colour textInk, juce::Colour highlightInk, juce::Colour highlightedTextInk) {
    Row result;
    result.separator = separator;
    if (separator) {
        auto bounds = area.reduced(5, 0);
        bounds.removeFromTop(bounds.getHeight() / 2 - 1);
        result.separatorDark = bounds.removeFromTop(1);
        result.separatorLight = bounds.removeFromTop(1);
        return result;
    }

    auto bounds = area.reduced(1, 1);
    result.highlighted = highlighted;
    result.highlight = bounds;
    result.highlightInk = highlightInk;
    result.textInk = highlighted ? highlightedTextInk : textInk;
    result.opacity = active ? 1.f : 0.3f;
    result.font = font;
    const float maxFontHeight = area.getHeight() / 1.3f;
    if (result.font.getHeight() > maxFontHeight) {
        result.font.setHeight(maxFontHeight);
    }
    result.shortcutFont = result.font;
    result.shortcutFont.setHeight(result.shortcutFont.getHeight() * 0.75f);
    result.shortcutFont.setHorizontalScale(0.95f);
    result.icon = { 1.f, float((bounds.getHeight() - 24) / 2), 24.f, 24.f };
    bounds.removeFromLeft(bounds.getHeight() * 5 / 4);
    result.image = hasImage;
    result.ticked = !hasImage && ticked;
    if (result.ticked) {
        result.icon = result.icon.reduced(2, 5);
        result.tickSize = juce::jmin(result.icon.getWidth(), result.icon.getHeight());
    }
    if (hasSubMenu) {
        result.hasSubMenu = true;
        const float arrowHeight = 0.6f * font.getAscent();
        const float x = float(bounds.removeFromRight(int(arrowHeight)).getX());
        const float centre = float(bounds.getCentreY());
        result.arrow = {{ { x, centre - arrowHeight * 0.5f }, { x, centre + arrowHeight * 0.5f },
                          { x + arrowHeight * 0.6f, centre } }};
    }
    bounds.removeFromRight(3);
    result.text = bounds;
    return result;
}

void paintBackground(juce::Graphics& graphics, const Background& frame) {
    graphics.fillAll(frame.fill);
    graphics.setColour(frame.stripe);
    for (int y = 0; y < frame.bounds.getHeight(); y += frame.stripeStep) {
        graphics.drawHorizontalLine(y, 0, frame.bounds.getWidth());
    }
    graphics.setGradientFill(frame.border);
    graphics.drawRect(frame.bounds);
}

void paintRow(juce::Graphics& graphics, const Row& frame, const juce::String& text,
              const juce::String& shortcut, const juce::Drawable* image, const juce::Path& tick) {
    if (frame.separator) {
        graphics.setColour(frame.separatorDarkInk);
        graphics.fillRect(frame.separatorDark);
        graphics.setColour(frame.separatorLightInk);
        graphics.fillRect(frame.separatorLight);
        return;
    }
    if (frame.highlighted) {
        graphics.setColour(frame.highlightInk);
        graphics.fillRect(frame.highlight);
    }
    graphics.setColour(frame.textInk);
    if (frame.opacity != 1.f) {
        graphics.setOpacity(frame.opacity);
    }
    graphics.setFont(frame.font);
    if (frame.image && image != nullptr) {
        image->drawWithin(graphics, frame.icon, juce::RectanglePlacement::centred | juce::RectanglePlacement::doNotResize, 1.f);
    } else if (frame.ticked) {
        graphics.fillPath(tick, juce::AffineTransform());
    }
    if (frame.hasSubMenu) {
        juce::Path arrow;
        arrow.addTriangle(frame.arrow[0], frame.arrow[1], frame.arrow[2]);
        graphics.fillPath(arrow);
    }
    MiscGraphics::drawCentredText(graphics, frame.text, text, juce::Justification::centredLeft);
    if (shortcut.isNotEmpty()) {
        graphics.setFont(frame.shortcutFont);
        MiscGraphics::drawCentredText(graphics, frame.text, shortcut, juce::Justification::centredRight);
    }
}

}
