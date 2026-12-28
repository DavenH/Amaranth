#include "PanelControlsPresentation.h"

namespace PanelControlsPresentation {
namespace {

int layoutColumn(juce::Rectangle<int> column, const std::vector<Slot>& slots,
                 std::vector<juce::Rectangle<int>>& placements) {
    const int height = column.getHeight();
    placements.reserve(slots.size());
    for (const auto& slot : slots) {
        auto bounds = column.removeFromTop(slot.expandedSize);
        if (slot.width > 24) {
            bounds.expand((slot.width - 24) / 2, 0);
        }
        placements.push_back(bounds);
    }
    return height - column.getHeight();
}

}

Frame frame(int width, int height, const Spec& spec) {
    Frame result;
    result.bounds = { 0, 0, width, height };
    auto bounds = result.bounds.reduced(4, 4);
    int captionTop = result.bounds.getY();

    if (spec.haveDomains) {
        result.domainLabel = bounds.removeFromTop(8);
        bounds.removeFromTop(2);
        result.domainCallout = bounds.removeFromTop(24).reduced(2, 0).translated(3, 0);
        result.domainCaptionBounds = { result.domainLabel.getX(), captionTop, result.domainLabel.getWidth(),
                                       result.domainCallout.getY() - captionTop };
        captionTop = result.domainCallout.getBottom();
        bounds.removeFromTop(14);
    }
    if (spec.drawLabel) {
        result.layerLabel = bounds.removeFromTop(11);
        result.layerCaptionBounds = { result.layerLabel.getX(), captionTop, result.layerLabel.getWidth(),
                                      result.layerLabel.getBottom() - captionTop };
    }

    auto layerBounds = bounds;
    const auto leftSide = layerBounds.removeFromLeft(24);
    const auto rightSide = layerBounds.removeFromRight(24);
    const int leftHeight = layoutColumn(leftSide, spec.leftItems, result.leftItems);
    const int rightHeight = layoutColumn(rightSide, spec.rightItems, result.rightItems);
    bounds.removeFromTop(juce::jmax(leftHeight, rightHeight));
    bounds.removeFromTop(6);

    for (int index = 0; index < spec.sliderCount; ++index) {
        result.sliders.push_back(bounds.removeFromTop(13));
        bounds.removeFromTop(4);
    }
    bounds.removeFromTop(bounds.getHeight() > 40 ? 6 : 0);
    if (spec.haveMeshSelector) {
        result.meshSelector = bounds.removeFromTop(24).reduced((bounds.getWidth() - 24) / 2, 0);
    }
    return result;
}

Outline outline(const juce::Rectangle<int>& itemBounds, bool translateUp1) {
    const auto bounds = itemBounds.translated(0, translateUp1 ? -1 : 0);
    Outline result;
    result.bounds = { bounds.getX() - 0.5f, bounds.getY() + 0.5f,
                      bounds.getWidth() + 1.f, bounds.getHeight() - 2.f };
    return result;
}

VerticalButtonPair verticalButtonPair(const juce::Rectangle<int>& bounds) {
    const auto top = bounds.withHeight(bounds.getHeight() / 2);
    return { top, top.translated(0, top.getHeight()) };
}

}
