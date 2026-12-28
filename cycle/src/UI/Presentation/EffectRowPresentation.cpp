#include "EffectRowPresentation.h"

namespace EffectRowPresentation {

Frame frame(int width, int height, int titleAdvance, int minTitleSize) {
    const int vertPad = (height - 36) / 3;
    const int titleWidth = titleAdvance + 4;
    const int rightSize = juce::jmax(minTitleSize, 10 + titleWidth);

    Frame result;
    result.remaining = { 0, 0, width, height };
    auto right = result.remaining.removeFromRight(rightSize);
    right.removeFromRight(5);
    right.removeFromTop(vertPad);
    result.title = right.removeFromTop(12).removeFromRight(juce::jmin(titleWidth, right.getWidth()));
    right.removeFromBottom(juce::jmin(5, vertPad));
    result.enable = right.removeFromRight(24).removeFromBottom(24);
    right.removeFromRight(4);
    result.extraTitle = right;
    return result;
}

KnobLayout knobLayout(juce::Rectangle<int> remaining, int rowWidth, int rowHeight, int count) {
    jassert(count > 0);
    const bool tiny = rowWidth < 250;
    const bool big = rowWidth > 400;
    const int minSize = juce::jmin(rowWidth, rowHeight);
    const int size = juce::jmin(int(minSize * 0.7f),
                              (remaining.getWidth() - (big ? 30 : !tiny ? 20 : 5)) / count);
    const int spacing = (remaining.getWidth() - count * size) / (count + 1);
    remaining.reduce(0, juce::jmax(0, (remaining.getHeight() - size) / 2));
    return { remaining, size, spacing };
}

juce::Rectangle<int> KnobLayout::next() {
    const auto bounds = remaining.removeFromLeft(size);
    remaining.removeFromLeft(spacing);
    return bounds;
}

Backdrop backdrop(int width, int height) {
    juce::Rectangle<int> bounds(0, 0, width, height);
    const auto gradient = bounds.removeFromRight(100);
    const auto ink = juce::Colour::greyLevel(0.25f);
    return { gradient, { float(gradient.getRight() - 10), float(gradient.getY()) },
             { float(gradient.getX()), float(gradient.getY()) }, ink, ink.withAlpha(0.f), true };
}

NameText knobName(juce::Rectangle<int> bounds, int textAdvance) {
    return { { bounds.getX() + (bounds.getWidth() - textAdvance) / 2, bounds.getBottom() + 2 },
             { 1, 1 }, juce::Colour::greyLevel(0.65f), juce::Colour::greyLevel(0.04f), 7.4f };
}

juce::Colour TitleStyle::brightInk() const {
    return juce::Colour::fromHSV(0.6f, saturation, brightness, 1.f);
}

juce::Colour TitleStyle::dimInk() const {
    return juce::Colour::fromHSV(0.6f, saturation, 0.f, 1.f);
}

TitleStyle titleStyle() {
    float offset = -0.8f;
  #ifdef JUCE_MAC
    offset -= 0.2f;
  #endif
    return { 15.f, juce::Font::bold, 0.f, 0.35f, { offset, offset } };
}

}
