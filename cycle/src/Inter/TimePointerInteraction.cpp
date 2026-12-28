#include <Algo/Resampling.h>

#include "TimePointerInteraction.h"

namespace TimePointerInteraction {

int coordinateColumnIndex(float progress, std::size_t count) {
    if (count < 2) {
        return -1;
    }
    const int size = int(count) - 1;
    return juce::jlimit(0, size - 1, int(progress * size));
}

juce::String coordinates(Buffer<const float> column, float worldX) {
    const float columnValue = Resampling::lerpC(column, worldX);
    const float bipolarValue = 2 * columnValue;
    return juce::String(worldX * 2, 2) + juce::String(L" \u03c0") + ", " + juce::String(bipolarValue, 2);
}

}
