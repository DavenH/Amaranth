#pragma once

#include <array>

#include "JuceHeader.h"

namespace QualitySettingsPresentation {

inline constexpr int controlHeight = 30;
inline constexpr int popupBorder = 2;
inline constexpr const char* tabLabel = "Quality";
inline constexpr const char* audioTitle = "Audio rendering";
inline constexpr const char* modulationTitle = "Modulation";
inline constexpr const char* realtimeLabel = "Realtime";
inline constexpr const char* renderLabel = "Render";
inline constexpr const char* oversamplingLabel = "Oversampling";
inline constexpr const char* resamplingLabel = "Resampling";
inline constexpr const char* controlRateLabel = "Control update rate";
inline constexpr const char* smoothingLabel = "Parameter smoothing";

struct Frame {
    juce::Rectangle<int> audioTitle;
    juce::Rectangle<int> modulationTitle;
    juce::Rectangle<int> realtimeTitle;
    juce::Rectangle<int> renderTitle;
    std::array<juce::Rectangle<int>, 4> labels;
    // Same order as CycleQualityOptions::controls.
    std::array<juce::Rectangle<int>, 5> controls;
    juce::Rectangle<int> smoothing;
    // Actual LookAndFeel_V2 drawToggleButton input for the original 22px button.
    juce::Rectangle<float> smoothingTick { 4.f, 2.75f, 16.5f, 16.5f };
};

Frame layout(juce::Rectangle<int> bounds);
juce::Point<int> popupChoiceSize(const juce::String& text, int width, int height);

}
