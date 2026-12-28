#pragma once

#include <array>

#include <Util/StringFunction.h>

#include "JuceHeader.h"

namespace OscillatorPanelPresentation {

struct Layout {
    // Volume, Octave, Duration.
    std::array<juce::Rectangle<int>, 3> sliders;
};

Layout layout(int width, int height);
StringFunction valueFormat(int index);
StringFunction consoleFormat(int index);
juce::String message(int index);
juce::String description(int index, double value);

}
