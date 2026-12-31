#include "UI/SidebarMediaRow.h"

#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

namespace {
constexpr int gap = 9;
constexpr int rowHeight = 106 + gap;
}

LibraryCardLayout::LibraryCardLayout(int width) :
        columns(juce::jmax(1, (width - gap) / (162 + gap)))
    ,   stride(juce::jmax(gap + 1, (width - gap) / columns)) {}

int LibraryCardLayout::height(int count) const {
    return juce::jmax(1, (count + columns - 1) / columns) * rowHeight + gap;
}

juce::Range<int> LibraryCardLayout::candidates(juce::Rectangle<int> clip, int count) const {
    const int first = juce::jlimit(0, count, clip.getY() / rowHeight * columns);
    const int last = juce::jlimit(first, count, (clip.getBottom() - gap + rowHeight - 1) / rowHeight * columns);
    return { first, last };
}

juce::Rectangle<int> LibraryCardLayout::card(int index) const {
    return { gap + index % columns * stride, gap + index / columns * rowHeight, stride - gap, rowHeight - gap };
}

int LibraryCardLayout::indexAt(juce::Point<int> position, int count) const {
    const int index = position.y / rowHeight * columns + position.x / stride;
    return juce::isPositiveAndBelow(index, count) && card(index).contains(position) ? index : -1;
}

namespace SidebarMediaRow {

void paintStar(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        bool favorite) {
    juce::Path star;
    star.addStar(bounds.getCentre(), 5, 3.5f, 7.f,
            -juce::MathConstants<float>::halfPi);
    graphics.setColour(favorite
            ? CanvasChromePalette::navigationAccent
            : CanvasChromePalette::mutedText.withAlpha(0.7f));
    if (favorite) {
        graphics.fillPath(star);
    } else {
        graphics.strokePath(star, juce::PathStrokeType(1.2f));
    }
}

juce::Rectangle<float> paintSampleFrame(juce::Graphics& graphics, juce::Rectangle<float> card, bool selected) {
    graphics.setColour(selected
            ? CanvasChromePalette::raisedSurface
            : CanvasChromePalette::surface);
    graphics.fillRoundedRectangle(card, 5.f);
    graphics.setColour(selected
            ? CanvasChromePalette::navigationAccent
            : CanvasChromePalette::border.withAlpha(0.55f));
    graphics.drawRoundedRectangle(card, 5.f, selected ? 1.2f : 0.8f);
    graphics.setColour(CanvasChromePalette::border.withAlpha(0.5f));
    graphics.drawHorizontalLine(juce::roundToInt(card.getY() + 26.f),
            card.getX() + 5.f, card.getRight() - 5.f);
    const auto preview = card.reduced(5.f).withTrimmedTop(23.f);
    graphics.setColour(CanvasChromePalette::insetBackground);
    graphics.fillRoundedRectangle(preview, 3.f);
    return preview;
}

}
}
