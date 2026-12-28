#include <UI/MiscGraphics.h>

#include "FileBrowserPresentation.h"

namespace FileBrowserPresentation {

juce::Colour headerInk() {
    return juce::Colour::greyLevel(0.7f);
}

Frame frame(int width, int height, bool haveList, bool havePreview) {
    // JUCE LookAndFeel_V2.cpp layoutFileBrowserComponent (SDK 8, original C1 delegate).
    constexpr int x = 8;
    constexpr int controlsHeight = 22;
    constexpr int upWidth = 50;
    constexpr int bottomHeight = controlsHeight + 8;
    int availableWidth = width - 2 * x;
    Frame result;
    if (havePreview) {
        const int previewWidth = availableWidth / 3;
        result.preview = { x + availableWidth - previewWidth, 0, previewWidth, height };
        availableWidth -= previewWidth + 4;
    }
    int y = 4;
    result.path = { x, y, availableWidth - upWidth - 6, controlsHeight };
    result.up = { x + availableWidth - upWidth, y, upWidth, controlsHeight };
    y += controlsHeight + 4;
    if (haveList) {
        result.list = { x, y, availableWidth, height - y - bottomHeight };
        y = result.list.getBottom() + 4;
    }
    result.filename = { x + 50, y, availableWidth - 50, controlsHeight };
    result.fileLabel = attachedLabel(result.filename, "file:");
    return result;
}

juce::Font labelFont() {
    return juce::Font(juce::FontOptions(15.f).withMetricsKind(juce::TypefaceMetricsKind::portable));
}

juce::BorderSize<int> labelBorder() {
    return { 1, 5, 1, 5 };
}

juce::Rectangle<int> attachedLabel(const juce::Rectangle<int>& editor, const juce::String& text) {
    // Label::componentMovedOrResized, with Label's unchanged default font/border.
    const auto font = labelFont();
    const int measured = juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, text) + 0.5f)
            + labelBorder().getLeftAndRight();
    const int width = juce::jmin(measured, editor.getX());
    return { editor.getX() - width, editor.getY(), width, editor.getHeight() };
}

juce::Path goUpArrow() {
    juce::Path result;
    result.addArrow(juce::Line<float>(50.f, 100.f, 50.f, 0.f), 40.f, 100.f, 50.f);
    return result;
}

juce::Colour goUpArrowInk() {
    return juce::Colour::greyLevel(0.64f);
}

juce::Rectangle<float> goUpImageBounds(int width, int height) {
    // DrawableButton::getImageBounds, ImageOnButtonBackground, edgeIndent = 3.
    const int indentX = juce::jmax(width / 4, juce::jmin(3, juce::roundToInt(width * 0.3f)));
    const int indentY = juce::jmax(height / 4, juce::jmin(3, juce::roundToInt(height * 0.3f)));
    return juce::Rectangle<int>(0, 0, width, height).reduced(indentX, indentY).toFloat();
}

Row row(int width, int height, bool directory, bool selected, int index) {
    const bool odd = (index & 1) != 0;
    const float oddLevel = directory ? 0.25f : 0.15f;
    const float evenLevel = directory ? 0.2f : 0.12f;
    const float middleDiff = selected ? -0.03f : odd ? 0.01f : -0.01f;
    const float brightness = selected ? 0.3f : odd ? oddLevel : evenLevel;
    const float saturation = directory ? 0.5f : 0.f;
    Row result;
    result.background.isRadial = false;
    result.background.point1 = { 0, 0 };
    result.background.point2 = { 0, float(height) };
    result.background.addColour(0, juce::Colour::fromHSV(0.1f, saturation, brightness, 1.f));
    result.background.addColour(0.5, juce::Colour::fromHSV(0.1f, saturation, brightness + middleDiff, 1.f));
    result.background.addColour(1, juce::Colour::fromHSV(0.1f, saturation, brightness, 1.f));
    result.filenameHeight = height * 0.7f;
    result.columns = width > 450 && !directory;
    if (result.columns) {
        const int sizeX = juce::roundToInt(width * 0.7f);
        const int dateX = juce::roundToInt(width * 0.8f);
        result.filename = { 15, 0, sizeX - 15, height };
        result.size = { sizeX, 0, dateX - sizeX - 8, height };
        result.date = { dateX, 0, width - 8 - dateX, height };
    } else {
        result.filename = { 15, 0, width - 15, height };
    }
    return result;
}

void paintRow(juce::Graphics& graphics, const Row& row, const juce::String& filename,
              const juce::String& size, const juce::String& date, const juce::Font& detailFont) {
    graphics.setGradientFill(row.background);
    graphics.fillAll();
    graphics.setColour(row.filenameInk);
    graphics.setFont(row.filenameHeight);
    if (row.columns) {
        MiscGraphics::drawCentredText(graphics, row.filename, filename, juce::Justification::centredLeft);
        graphics.setFont(detailFont);
        graphics.setColour(row.detailInk);
        graphics.drawFittedText(size, row.size, juce::Justification::centredRight, 1);
        graphics.drawFittedText(date, row.date, juce::Justification::centredRight, 1);
    } else {
        graphics.drawFittedText(filename, row.filename, juce::Justification::centredLeft, 1);
    }
}

}
