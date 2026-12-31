#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace CycleV2 {

struct LibraryCardLayout {
    explicit LibraryCardLayout(int width);
    int height(int count) const;
    juce::Range<int> candidates(juce::Rectangle<int> clip, int count) const;
    juce::Rectangle<int> card(int index) const;
    int indexAt(juce::Point<int> position, int count) const;

    int columns;
    int stride;
};

namespace SidebarMediaRow {

void paintStar(juce::Graphics& graphics, juce::Rectangle<float> bounds, bool favorite);

juce::Rectangle<float> paintSampleFrame(juce::Graphics&, juce::Rectangle<float> card, bool selected);

}
}
