#pragma once

#include <array>

#include <UI/Presentation/PanelControlsPresentation.h>
#include <UI/Presentation/SelectorPresentation.h>

namespace EnvelopeControlsPresentation {

enum class Action { Enable, AddLayer, RemoveLayer, Configuration, Loop, Sustain };

struct ActionSpec {
    juce::Point<int> iconCell;
    const char* hint {};
};

ActionSpec action(Action which);
juce::Rectangle<int> configurationPulloutSource();

// Original RetractableCallout, LayerAddRemover and SelectorPanel size facts.
// C1 supplies its live expanded sizes, including an explicitly collapsed callout.
struct ExpandedSizes {
    int groups { 101 };
    int loop { 51 };
    int addRemove { 36 };
    int layerSelector { 36 };
};

struct Frame {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> enable;
    juce::Rectangle<int> groupSelector;
    std::array<juce::Rectangle<int>, 4> groups;
    juce::Rectangle<int> loopSelector;
    std::array<juce::Rectangle<int>, 2> loops;
    juce::Rectangle<int> addRemove;
    juce::Rectangle<int> addLayer;
    juce::Rectangle<int> removeLayer;
    juce::Rectangle<int> layerSelector;
    juce::Rectangle<int> layerNext;
    juce::Rectangle<int> layerPrevious;
    juce::Rectangle<int> meshChooser;
    juce::Rectangle<int> configuration;
    // The raw (7,6) overlay is drawn after children, at its original 24px size.
    juce::Rectangle<int> configurationPullout;
    // Group, loop, enable, add/remove, layer selector. Absent layer outlines are empty.
    std::array<PanelControlsPresentation::Outline, 5> outlines;
};

// Envelope2D::Controls' original removal/clipping recipe; O(1), no domain state.
Frame frame(int width, int height, bool showLayerSelector, const ExpandedSizes& sizes = {});

using LayerLabels = SelectorPresentation::Labels;

// SelectorPanel's original numeric placement; only native font measurement varies.
LayerLabels layerLabels(const juce::Rectangle<int>& bounds, int index, int count, int currentTextWidth);

}
