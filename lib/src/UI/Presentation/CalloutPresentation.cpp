#include "CalloutPresentation.h"

namespace CalloutPresentation {

int expandedSize(int iconCount, bool alwaysCollapsed) {
    return alwaysCollapsed ? collapsedSize() : iconCount * 25 + 1;
}

int collapsedSize() {
    return 25;
}

bool isCollapsed(int width, int height, int iconCount, bool horizontal, bool alwaysCollapsed) {
    return (horizontal ? width : height) < expandedSize(iconCount, alwaysCollapsed);
}

Frame frame(int width, int height, bool horizontal, bool alwaysCollapsed,
            const std::vector<juce::Rectangle<int>>& previousIcons) {
    Frame result;
    const int count = int(previousIcons.size());
    result.retracted = isCollapsed(width, height, count, horizontal, alwaysCollapsed) || alwaysCollapsed;
    result.icons = previousIcons;
    if (result.retracted) {
        result.pullout = { 0, 0, horizontal ? 24 : count * 25, horizontal ? count * 25 : 24 };
    } else {
        for (int index = 0; index < count; ++index) {
            result.icons[std::size_t(index)] = { horizontal ? index * 24 : 0,
                                               horizontal ? 0 : index * 24, 24, 24 };
        }
    }
    return result;
}

Popup popup(int iconCount, bool horizontal) {
    Popup result;
    result.offset = horizontal ? juce::Point<int>(26, 2) : juce::Point<int>(2, 26);
    result.size = horizontal ? juce::Point<int>(iconCount * 26, 26) : juce::Point<int>(26, iconCount * 26);
    for (int index = 0; index < iconCount; ++index) {
        result.icons.emplace_back(horizontal ? 1 + index * 25 : 1, horizontal ? 0 : 1 + index * 25, 24, 24);
    }
    return result;
}

PopupStyle popupStyle(int width, int height, bool horizontal, float backgroundOpacity) {
    PopupStyle result;
    result.fill = juce::Colours::black.withAlpha(backgroundOpacity);
    result.border = juce::ColourGradient(juce::Colours::darkgrey, horizontal ? width : 0,
            horizontal ? 0 : height, juce::Colour::greyLevel(0.12f), 0, 0, false);
    const float right = float(width - 1);
    const float bottom = float(height - 1);
    if (horizontal) {
        result.edges = { { right, 0, right, float(height) },
                         { 0, bottom, float(width), bottom }, { 0, 0, float(width), 0 } };
    } else {
        result.edges = { { 0, bottom, float(width), bottom },
                         { right, 0, right, float(height) }, { 0, 0, 0, float(height) } };
    }
    return result;
}

juce::Point<int> pulloutCell(bool horizontal) {
    return { 7, horizontal ? 6 : 7 };
}

void paintPopup(juce::Graphics& graphics, const PopupStyle& style) {
    graphics.fillAll(style.fill);
    graphics.setGradientFill(style.border);
    for (const auto& edge : style.edges) {
        if (edge.isVertical()) {
            graphics.drawVerticalLine(int(edge.getStartX()), edge.getStartY(), edge.getEndY());
        } else {
            graphics.drawHorizontalLine(int(edge.getStartY()), edge.getStartX(), edge.getEndX());
        }
    }
}

Interaction update(Interaction previous, Event event) {
    switch (event) {
        case Event::TriggerEntered: return { true, false };
        case Event::PopupEntered: return { previous.visible, false };
        case Event::TriggerExited:
        case Event::PopupExited: return { previous.visible, true };
        case Event::HideTimeout:
        case Event::Closed: return {};
    }
    return previous;
}

}
