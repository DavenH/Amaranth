#pragma once

#include <Util/StringFunction.h>

namespace OscillatorLayerParameterPresentation {

inline constexpr double interval = 0.025;
inline constexpr double defaultValue = 0.5;

struct Spec {
    juce::String label;
    juce::String help;
    StringFunction value;
    StringFunction console;
};

Spec pan();
Spec range(bool magnitude);

}
