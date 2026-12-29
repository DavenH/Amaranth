#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace CycleV2::SidebarMediaRow {

constexpr int height = 84;

struct HeaderLabelsLayout {
    juce::Rectangle<float> title;
    std::array<juce::Rectangle<float>, 4> tags;
    int tagCount {};
};

HeaderLabelsLayout headerLabelsLayout(
        juce::Rectangle<float> card,
        juce::Rectangle<float> favorite,
        const juce::StringArray& tags);

juce::Rectangle<float> patternFavoriteBounds(juce::Rectangle<float> slot);
juce::Rectangle<float> cardBounds(juce::Rectangle<float> slot);
juce::Rectangle<float> patternPreviewBounds(juce::Rectangle<float> slot);
void paintStar(juce::Graphics& graphics, juce::Rectangle<float> bounds, bool favorite);

juce::Rectangle<float> paintPatternFrame(
        juce::Graphics& graphics,
        juce::Rectangle<float> slot,
        bool selected);

void paintPatternLabels(
        juce::Graphics& graphics,
        juce::Rectangle<float> slot,
        const juce::String& title,
        const juce::StringArray& tags,
        bool favorite);

}
