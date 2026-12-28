#include "ControlsStripPresentation.h"

namespace ControlsStripPresentation {
namespace {

int expandedExtent(const Slot* slots, std::size_t slotCount) {
    int extent = 0;
    for (std::size_t index = 0; index < slotCount; ++index) {
        if (slots[index].visible) {
            extent += slots[index].expandedSize + 1;
        }
    }
    return extent;
}

}

Frame frame(int width, int height, const Slot* slots, std::size_t slotCount) {
    Frame result;
    result.horizontal = width > height;
    result.slots.resize(slotCount);

    int remaining = expandedExtent(slots, slotCount);
    const int major = result.horizontal ? width : height;
    const int minor = result.horizontal ? height : width;
    int position = 0;
    for (std::size_t index = 0; index < slotCount; ++index) {
        const auto& slot = slots[index];
        if (!slot.visible) {
            continue;
        }

        remaining -= slot.expandedSize + 1;
        const bool expanded = position + slot.expandedSize + remaining < major && !slot.alwaysCollapsed;
        const int size = expanded ? slot.expandedSize : slot.collapsedSize;
        const int excess = (minor - slot.minorSize) / 2;
        const juce::Rectangle<int> bounds = result.horizontal
                ? juce::Rectangle<int>(position, excess, size + 1, slot.minorSize)
                : juce::Rectangle<int>(excess, position, slot.minorSize, size + 1);
        result.slots[index] = { bounds, true, !expanded };
        position += size;
    }
    return result;
}

}
