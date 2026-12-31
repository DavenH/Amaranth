#pragma once

#include <JuceHeader.h>

namespace CycleV2 {

// Accumulate before MIDI quantization. A sensitivity change affects only the next movement.
class VerticalDialDrag {
public:
    VerticalDialDrag(double initialValue = 0., float startY = 0.f) :
            unitValue (initialValue)
        ,   previousY (startY) {}

    double update(float y, double pixelsForFullRange) {
        const auto movement = previousY - y;
        previousY = y;
        unitValue = juce::jlimit(0., 1., unitValue + movement / pixelsForFullRange);
        return unitValue;
    }

private:
    double unitValue;
    float previousY;
};

}
