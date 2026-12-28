#include "PanelSplitGeometry.h"

#include "JuceHeader.h"

namespace PanelSplitGeometry {

AxisSizes splitAxis(int length, float portion, int border, const Constraints& constraints) noexcept {
    const int available = length - border;
    int first = juce::roundToInt(available * portion);
    int second = juce::roundToInt(available * (1 - portion));

    if (constraints.minFirst > first) {
        first = constraints.minFirst;
        second = available - first;
    } else if (constraints.minSecond > second) {
        second = constraints.minSecond;
        first = available - second;
    }

    if (constraints.maxFirst < first) {
        first = constraints.maxFirst;
        second = available - first;
    } else if (constraints.maxSecond < second) {
        second = constraints.maxSecond;
        first = available - second;
    }

    return { first, second };
}

Layout splitBounds(const Rect& bounds, bool sideBySide, float portion, int border, const Constraints& constraints) noexcept {
    const auto sizes = splitAxis(sideBySide ? bounds.width : bounds.height, portion, border, constraints);

    if (sideBySide) {
        return {
            { bounds.x, bounds.y, sizes.first, bounds.height },
            { bounds.x + sizes.first + border, bounds.y, sizes.second, bounds.height },
            { bounds.x + sizes.first, bounds.y - 2, border + 2, bounds.height + 4 }
        };
    }

    return {
        { bounds.x, bounds.y, bounds.width, sizes.first },
        { bounds.x, bounds.y + sizes.first + border, bounds.width, sizes.second },
        { bounds.x - 2, bounds.y + sizes.first, bounds.width + 4, border }
    };
}

}
