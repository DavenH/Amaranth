#pragma once

#include <optional>

#include "JuceHeader.h"

namespace AxeToolInteraction {

inline constexpr float defaultRadius = 0.04f;

// Pan keeps its original precedence; the host retains its radius and feedback.
std::optional<float> wheelRadius(float radius, float deltaY, bool smooth, bool shift, bool command);
juce::String radiusFeedback(float radius);

}
