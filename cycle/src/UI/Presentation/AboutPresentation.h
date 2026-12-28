#pragma once

#include "JuceHeader.h"

namespace AboutPresentation {

inline constexpr int menuId = 1;
inline constexpr const char* menuTitle = "Help";
inline constexpr const char* menuLabel = "About";
inline constexpr const char* closeLabel = "Close";
inline constexpr const char* attribution = "by Amaranth Audio, 2024";
inline constexpr int width = 350;
inline constexpr int height = 300;
inline constexpr float textHeight = 16.f;

struct Frame {
    juce::Rectangle<int> logo;
    juce::Rectangle<int> version;
    juce::Rectangle<int> attribution;
    juce::Rectangle<int> close;
};

Frame frame(int width, int height);
juce::Colour textInk();
juce::String versionLine(int build);

}
