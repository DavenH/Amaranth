#pragma once

#include <vector>

#include "JuceHeader.h"

namespace CalloutPresentation {

inline constexpr int hideDelayMs = 400;

struct Frame {
    bool retracted {};
    juce::Rectangle<int> pullout;
    std::vector<juce::Rectangle<int>> icons;
};

int expandedSize(int iconCount, bool alwaysCollapsed = false);
int collapsedSize();
bool isCollapsed(int width, int height, int iconCount, bool horizontal, bool alwaysCollapsed);
// Removed child components retain their bounds until expanded or shown in the popup.
Frame frame(int width, int height, bool horizontal, bool alwaysCollapsed,
            const std::vector<juce::Rectangle<int>>& previousIcons);

struct Popup {
    juce::Point<int> offset;
    juce::Point<int> size;
    std::vector<juce::Rectangle<int>> icons;
};

struct PopupStyle {
    juce::Colour fill;
    juce::ColourGradient border;
    std::vector<juce::Line<float>> edges;
};

Popup popup(int iconCount, bool horizontal);
PopupStyle popupStyle(int width, int height, bool horizontal, float backgroundOpacity = 0.5f);
juce::Point<int> pulloutCell(bool horizontal);
void paintPopup(juce::Graphics& graphics, const PopupStyle& style);

enum class Event { TriggerEntered, TriggerExited, PopupEntered, PopupExited, HideTimeout, Closed };

struct Interaction {
    bool visible {};
    bool hidePending {};
};

Interaction update(Interaction previous, Event event);

}
