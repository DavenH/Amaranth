#include <UI/Presentation/ViewportNavigation.h>

#include "AxeToolInteraction.h"

namespace AxeToolInteraction {

std::optional<float> wheelRadius(float radius, float deltaY, bool smooth, bool shift, bool command) {
    const auto action = ViewportNavigation::wheelAction(deltaY, smooth, shift, command);
    if (action.kind == ViewportNavigation::WheelKind::Pan) {
        return std::nullopt;
    }
    return radius * (deltaY < 0 ? 1.5f : 0.667f);
}

juce::String radiusFeedback(float radius) {
    return "Axe size: " + juce::String(radius, 1);
}

}
