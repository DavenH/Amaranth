#pragma once

#include <cstddef>
#include <vector>

#include "JuceHeader.h"

namespace ControlsStripPresentation {

// Sizes and visibility are supplied by the host, including the pre-layout minor size.
struct Slot {
    int expandedSize {};
    int collapsedSize {};
    int minorSize { 24 };
    bool visible { true };
    bool alwaysCollapsed {};
};

struct Placement {
    juce::Rectangle<int> bounds;
    bool visible {};
    // This is the requested collapse state; the host retains any never-collapsed override.
    bool collapsed {};
};

struct Frame {
    bool horizontal {};
    std::vector<Placement> slots;
};

// Original strict-fit/overlapping-pixel policy; suffix accounting is O(slotCount).
Frame frame(int width, int height, const Slot* slots, std::size_t slotCount);

}
