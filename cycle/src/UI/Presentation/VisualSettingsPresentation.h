#pragma once

#include <array>

#include "JuceHeader.h"

namespace VisualSettingsPresentation {

inline constexpr const char* tabLabel = "Visual";
inline constexpr const char* editingTitle = "Editing";
inline constexpr const char* inputTitle = "Input and dialogs";
inline constexpr std::array<const char*, 5> labels {
    "Snap to grid", "Prevent line collisions", "Update graphics during drags",
    "Select with right click", "Use native file dialogs"
};
inline constexpr int minimumContentHeight = 298;

struct Frame {
    juce::Rectangle<int> editing;
    juce::Rectangle<int> input;
    std::array<juce::Rectangle<int>, 5> controls;
    // Actual LookAndFeel_V2 bounds for an original 32px-high ToggleButton.
    juce::Rectangle<float> tick { 4.f, 7.75f, 16.5f, 16.5f };
    int textInset { 22 };
};

Frame layout(juce::Rectangle<int> bounds);

}
