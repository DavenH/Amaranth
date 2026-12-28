#pragma once

#include <cstddef>

#include <JuceHeader.h>
#include <Array/Buffer.h>

namespace TimePointerInteraction {

// Original coordinate readout selects at most the penultimate processed column.
// Fewer than two columns requests the generic XY feedback instead.
int coordinateColumnIndex(float progress, std::size_t count);
juce::String coordinates(Buffer<const float> column, float worldX);

}
