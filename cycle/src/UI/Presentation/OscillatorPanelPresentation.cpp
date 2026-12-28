#include <cmath>

#include "OscillatorPanelPresentation.h"

namespace OscillatorPanelPresentation {

Layout layout(int width, int height) {
    constexpr int space = 3;
    const int sliderHeight = height - 2 * space;
    const int sliderWidth = int((width - 4 * space) * 0.3333f + 0.5f);

    Layout result;
    for (int index = 0; index < int(result.sliders.size()); ++index) {
        result.sliders[index] = { sliderWidth * index + (index + 1) * space, space, sliderWidth, sliderHeight };
    }
    return result;
}

StringFunction valueFormat(int index) {
    switch (index) {
        case 0:
            return StringFunction().mul(2.0).sub(1.).mul(18.);
        case 1:
            return StringFunction(0).sub(0.5).mul(4.).add(0.5).rnd();
        case 2:
            // Preserve the console's original mapped-value power, not the DSP duration mapping.
            return StringFunction(0).mul(8.0).sub(3.).pow(M_E).rnd();
        default:
            return {};
    }
}

StringFunction consoleFormat(int index) {
    const juce::String suffixes[] { " dB", " octaves", " seconds" };
    if (index < 0 || index >= 3) {
        return {};
    }
    return valueFormat(index).withPostString(suffixes[index]);
}

juce::String message(int index) {
    const juce::String messages[] { "Volume", "Octave", "Duration" };
    return index >= 0 && index < 3 ? messages[index] : juce::String();
}

juce::String description(int index, double value) {
    if (index < 0 || index >= 3) {
        return {};
    }
    return consoleFormat(index).toString(value) + " - " + message(index);
}

}
