#include "DraggerPresentation.h"

namespace DraggerPresentation {

Frame frame(int width, int height, Orientation orientation) noexcept {
    const bool sideBySide = orientation == Orientation::SideBySide;
    Frame result;
    result.fill = {
        sideBySide ? juce::Rectangle<int>(2, 0, width - 6, height)
                   : juce::Rectangle<int>(0, 2, width, height - 4),
        juce::Colour::greyLevel(0.1f)
    };
    result.gripRect = sideBySide ? juce::Rectangle<int>(width / 2 - 1, (height - 80) / 2, 1, 80)
                                : juce::Rectangle<int>((width - 80) / 2, height / 2, 80, 1);
    result.gripColour = juce::Colour::greyLevel(0.08f);
    const auto dark = juce::Colour::greyLevel(0.15f);
    const auto light = juce::Colour::greyLevel(0.4f);
    const int dx = sideBySide ? 0 : 1;
    const int dy = sideBySide ? 1 : 0;

    for (int i = 0; i < 25; ++i) {
        const int x = result.gripRect.getX() + i * 3 * dx;
        const int y = result.gripRect.getY() + i * 3 * dy;
        result.stippleRects[i * 2] = { { x + dx, y + dy, 1, 1 }, dark };
        result.stippleRects[i * 2 + 1] = { { x + 2 * dx, y + 2 * dy, 1, 1 }, light };
    }

    return result;
}

Frame frame(int width, int height, bool sideBySide) noexcept {
    return frame(width, height, sideBySide ? Orientation::SideBySide : Orientation::Stacked);
}

void paint(juce::Graphics& graphics, const Frame& frame) {
    graphics.setColour(frame.fill.colour);
    graphics.fillRect(frame.fill.bounds);
    graphics.setColour(frame.gripColour);
    graphics.fillRect(frame.gripRect);

    for (const auto& stipple : frame.stippleRects) {
        graphics.setColour(stipple.colour);
        graphics.fillRect(stipple.bounds);
    }
}

}
