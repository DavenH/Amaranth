#pragma once

#include <Util/StringFunction.h>

#include "JuceHeader.h"

namespace EffectKnobPresentation {

struct Spec {
    juce::String caption;
    juce::String hint;
    StringFunction display {};
    StringFunction console { 2 };

    juce::String displayText(double value);
    juce::String consoleText(double value);
    juce::String description(double value);
};

}
