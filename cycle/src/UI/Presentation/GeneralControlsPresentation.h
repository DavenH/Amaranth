#pragma once

#include <array>
#include <vector>

#include "JuceHeader.h"

namespace GeneralControlsPresentation {

enum class Cluster { Tool, Preset, Transport, Surface };
enum class PresetAction { Save, Browser, Previous, Next };

struct Slot {
    int expandedSize {};
    bool alwaysCollapsed {};
};

struct Frame {
    std::vector<juce::Rectangle<int>> callouts;
};

struct Caption {
    juce::Point<int> baselineCentre;
    juce::Rectangle<int> clip;
};

struct Button {
    juce::Point<int> cell;
    const char* help {};
    const char* keys {};
};

std::vector<Slot> originalSlots();
Frame frame(int width, int height, const std::vector<Slot>& slots);
Frame frame(int width, int height);
const std::array<Button, 4>& presetButtons();
const std::array<Button, 4>& toolButtons();
const std::array<Button, 3>& transportButtons();
const Button& pauseButton();
juce::Point<int> toolTriggerCell();
std::array<int, 2> captionSpan(Cluster cluster);
// Stable typography facts: collapsed anchor comes from the admitted callout;
// expanded anchor retains the original caption span. Callout geometry is unchanged.
Caption caption(const Frame& frame, Cluster cluster, int availableWidth);

}
