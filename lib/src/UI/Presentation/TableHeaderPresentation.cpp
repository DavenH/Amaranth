#include <UI/MiscGraphics.h>

#include "TableHeaderPresentation.h"

namespace TableHeaderPresentation {

juce::Colour background() {
    return juce::Colour::greyLevel(0.08f);
}

Column column(const juce::String& title, int width, int height,
              bool hovered, bool pressed, bool sorted, bool ascending) {
    Column result;
    result.title = title;
    result.fill = { 0, 0, width - 1, height - 1 };
    result.background = juce::Colour::fromHSV(0.6f, 0.4f, pressed ? 0.3f : hovered ? 0.4f : 0.25f, 1.f);
    result.arrowInk = juce::Colour::greyLevel(0.64f);
    result.textInk = juce::Colour::greyLevel(0.65f);
    result.shadowInk = juce::Colour::greyLevel(0.04f);
    result.fontHeight = float(height) * 0.5f + 1;
    result.baseline = { 4, 3 * height / 4 - 2 };
    result.sorted = sorted;

    const float top = float(height) * (ascending ? 0.4f : 0.6f);
    const float bottom = float(height) - top;
    const float arrowWidth = float(height) * 0.5f;
    const float x = float(width - 4) - arrowWidth * 1.25f;
    result.arrow = {{ { x, bottom }, { x + arrowWidth * 0.5f, top }, { x + arrowWidth, bottom } }};
    return result;
}

void paintColumn(juce::Graphics& graphics, const Column& column) {
    graphics.setColour(column.background);
    graphics.fillRect(column.fill);
    if (column.sorted) {
        juce::Path arrow;
        arrow.addTriangle(column.arrow[0], column.arrow[1], column.arrow[2]);
        graphics.setColour(column.arrowInk);
        graphics.fillPath(arrow);
    }

    graphics.setFont(column.fontHeight);
    MiscGraphics::drawShadowedText(graphics, column.title, column.baseline.x, column.baseline.y,
                                  graphics.getCurrentFont(), column.textInk.getFloatRed());
}

}
