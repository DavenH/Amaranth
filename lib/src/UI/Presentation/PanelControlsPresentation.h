#pragma once

#include <vector>

#include "JuceHeader.h"

namespace PanelControlsPresentation {

// PanelControls requests expanded slots, including hidden/collapsed items.
// The original rectangle removal clamps their bounds to remaining column space.
// These are size facts only; component ownership and callout behavior stay with the host.
struct Slot {
    int expandedSize {};
    int width { 24 };
};

struct Spec {
    std::vector<Slot> leftItems;
    std::vector<Slot> rightItems;
    int sliderCount {};
    bool haveDomains {};
    bool drawLabel {};
    bool haveMeshSelector {};
};

struct Frame {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> domainLabel;
    juce::Rectangle<int> domainCaptionBounds;
    juce::Rectangle<int> domainCallout;
    juce::Rectangle<int> layerLabel;
    juce::Rectangle<int> layerCaptionBounds;
    std::vector<juce::Rectangle<int>> leftItems;
    std::vector<juce::Rectangle<int>> rightItems;
    std::vector<juce::Rectangle<int>> sliders;
    juce::Rectangle<int> meshSelector;
};

struct Outline {
    juce::Rectangle<float> bounds;
    float cornerRadius { 2.f };
    float thickness { 1.f };
    juce::Colour ink { juce::Colour::greyLevel(0.02f) };
};

struct VerticalButtonPair {
    juce::Rectangle<int> first;
    juce::Rectangle<int> second;
};

// Original two-column removal/clipping and integer-centering policy, O(slotCount + sliderCount).
Frame frame(int width, int height, const Spec& spec);
Outline outline(const juce::Rectangle<int>& itemBounds, bool translateUp1 = false);
VerticalButtonPair verticalButtonPair(const juce::Rectangle<int>& bounds);

}
