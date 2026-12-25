#include "UI/Trackpad.h"

namespace Daw {

void PinchAxis::observe(juce::Point<float> separation) {
    current = { std::abs(separation.x), std::abs(separation.y) };
    if (!initial) {
        initial = current;
    }
}

bool PinchAxis::vertical() {
    if (!initial) {
        return false;
    }
    if (!locked) {
        // Use finger orientation until separation has changed by two device points.
        const auto movement = current - *initial;
        const auto axis = movement.getDistanceSquaredFromOrigin() >= 4.f ? movement : current;
        locked = std::abs(axis.y) > std::abs(axis.x);
    }
    return *locked;
}

void PinchAxis::reset() {
    initial.reset();
    locked.reset();
}

}
