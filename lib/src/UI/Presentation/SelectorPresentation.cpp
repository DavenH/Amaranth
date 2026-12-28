#include "SelectorPresentation.h"

namespace SelectorPresentation {

juce::Point<int> arrowAtlasCell() { return { 6, 6 }; }
juce::Rectangle<int> topArrowSource() { return { 0, 0, 11, 7 }; }
juce::Rectangle<int> bottomArrowSource() { return { 0, 7, 11, 7 }; }

Frame frame(const juce::Rectangle<int>& bounds) {
    const int width = bounds.getWidth();
    const int height = bounds.getHeight();
    const int arrowX = bounds.getX() + (width - 11) / 2;
    const int nextY = bounds.getY() + 3 * height / 4 - 2;
    return { bounds, { arrowX, bounds.getY(), 11, 7 }, { arrowX, nextY, 11, 7 },
             { bounds.getX() + 1, bounds.getY() + 1, width - 1, height / 4 },
             { bounds.getX() + 1, nextY, width - 1, height / 4 } };
}

Labels labels(const juce::Rectangle<int>& bounds, int index, int count, int currentTextWidth) {
    const bool smallCurrent = index > 8;
    const bool smallTotal = count > 9;
    const int baseline = bounds.getY() + bounds.getHeight() / 2 + 3;
    Labels result;
    result.current = juce::String(index + 1);
    result.total = juce::String(count);
    result.currentHeight = smallCurrent ? 11.f : 13.f;
    result.currentInk = juce::Colour::greyLevel(smallCurrent ? 0.8f : 0.74f);
    result.currentBaseline = { bounds.getX() + (bounds.getWidth() - currentTextWidth) / 2
                                      + (smallCurrent || smallTotal ? -6 : 1), baseline };
    result.totalBaseline = { bounds.getRight() - (smallCurrent ? 11 : smallTotal ? 12 : 7), baseline };
    return result;
}

}
