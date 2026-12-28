#include <cmath>

#include "HSliderInput.h"

namespace HSliderInput {

double wheelValue(double value, const juce::NormalisableRange<double>& range,
                  float deltaX, float deltaY, bool reversed) {
    const auto amount = (std::abs(deltaX) > std::abs(deltaY) ? -deltaX : deltaY) * (reversed ? -1.0f : 1.0f);
    const auto position = juce::jlimit(0.0, 1.0, range.convertTo0to1(value) + amount * 0.15);
    const auto delta = range.convertFrom0to1(position) - value;
    if (juce::approximatelyEqual(delta, 0.0)) {
        return value;
    }
    const auto next = value + juce::jmax(range.interval, std::abs(delta)) * (delta < 0 ? -1.0 : 1.0);
    return range.snapToLegalValue(next);
}

}
