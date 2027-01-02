#pragma once

#include <JuceHeader.h>

namespace Amaranth::Properties {

// Accumulate before quantization. A sensitivity change affects only the next movement.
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

    void updateSlider(juce::Slider& slider, float y, double pixelsForFullRange) {
        if (slider.isEnabled() && slider.getThumbBeingDragged() == 0) {
            const double position = update(y, pixelsForFullRange);
            slider.setValue(slider.proportionOfLengthToValue(position), juce::sendNotificationSync);
        }
    }

private:
    double unitValue;
    float previousY;
};

}
