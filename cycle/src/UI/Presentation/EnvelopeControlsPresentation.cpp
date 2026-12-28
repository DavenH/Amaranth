#include <UI/Presentation/IconButtonPresentation.h>
#include <UI/Presentation/CalloutPresentation.h>

#include "EnvelopeControlsPresentation.h"

namespace EnvelopeControlsPresentation {
namespace {

PanelControlsPresentation::Outline outline(const juce::Rectangle<int>& bounds, bool translateUp = false) {
    auto result = PanelControlsPresentation::outline(bounds, translateUp);
    result.ink = juce::Colours::black;
    return result;
}

void layoutLayers(Frame& result, juce::Rectangle<int>& right, const ExpandedSizes& sizes) {
    right.removeFromTop(8);
    result.addRemove = right.removeFromTop(sizes.addRemove);
    const int halfHeight = result.addRemove.getHeight() / 2;
    result.addLayer = result.addRemove.withHeight(halfHeight);
    result.removeLayer = result.addLayer.translated(0, halfHeight);
    right.removeFromTop(4);
    result.layerSelector = right.removeFromTop(sizes.layerSelector);

    const auto selector = SelectorPresentation::frame(result.layerSelector);
    result.layerNext = selector.previousRegion;
    result.layerPrevious = selector.nextRegion;
    result.outlines[3] = outline(result.addRemove);
    result.outlines[4] = outline(result.layerSelector);
}

}

ActionSpec action(Action which) {
    switch (which) {
        case Action::Enable:        return { { 5, 5 }, "Enable envelope" };
        case Action::AddLayer:      return { { 4, 7 }, "Add Scratch Channel" };
        case Action::RemoveLayer:   return { { 5, 7 }, "Remove Scratch Channel" };
        case Action::Configuration: return { { 9, 1 }, "Envelope Options" };
        case Action::Loop:          return { { 4, 3 }, "Toggle vertex as loop start (select one, at least 2 behind sustain)" };
        case Action::Sustain:       return { { 5, 3 }, "Toggle vertex as sustain (select exactly one)" };
    }
    return {};
}

juce::Rectangle<int> configurationPulloutSource() {
    return IconButtonPresentation::atlasCell(7, 6);
}

Frame frame(int width, int height, bool showLayerSelector, const ExpandedSizes& sizes) {
    Frame result;
    result.bounds = { 0, 0, width, height };
    auto bounds = result.bounds.reduced(4, 4);
    auto layerBounds = bounds;
    auto left = layerBounds.removeFromLeft(24);
    auto right = layerBounds.removeFromRight(24);

    left.removeFromTop(1);
    result.enable = left.removeFromTop(25);
    left.removeFromTop(8);
    right.removeFromTop(1);
    result.groupSelector = left.removeFromTop(sizes.groups);
    result.loopSelector = right.removeFromTop(sizes.loop);
    const auto loopFrame = CalloutPresentation::frame(result.loopSelector.getWidth(), result.loopSelector.getHeight(),
            false, false, std::vector<juce::Rectangle<int>>(result.loops.size()));
    if (!loopFrame.retracted) {
        for (std::size_t index = 0; index < result.loops.size(); ++index) {
            result.loops[index] = loopFrame.icons[index].translated(result.loopSelector.getX(), result.loopSelector.getY());
        }
    }
    for (int index = 0; index < int(result.groups.size()); ++index) {
        result.groups[index] = { result.groupSelector.getX(), result.groupSelector.getY() + 24 * index, 24, 24 };
    }
    if (showLayerSelector) {
        layoutLayers(result, right, sizes);
    }

    const int leftHeight = layerBounds.getHeight() - left.getHeight();
    const int rightHeight = layerBounds.getHeight() - right.getHeight();
    bounds.removeFromTop(juce::jmax(leftHeight, rightHeight));
    if (bounds.getHeight() > 40) {
        bounds.removeFromTop(8);
    }
    result.meshChooser = bounds.removeFromLeft(24).removeFromTop(24);
    result.configuration = bounds.removeFromRight(24).removeFromTop(24);
    result.configurationPullout = { result.configuration.getX(), result.configuration.getY(), 24, 24 };
    result.outlines[0] = outline(result.groupSelector, true);
    result.outlines[1] = outline(result.loopSelector, true);
    result.outlines[2] = outline(result.enable.expanded(0, 1));
    return result;
}

LayerLabels layerLabels(const juce::Rectangle<int>& bounds, int index, int count, int currentTextWidth) {
    return SelectorPresentation::labels(bounds, index, count, currentTextWidth);
}

}
