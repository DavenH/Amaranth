#pragma once

#include <optional>

#include <JuceHeader.h>
#include <Array/Buffer.h>

namespace SpectrumPointerInteraction {

// Harmonic-only tail of SpectrumInter2D's original authored hit lookup.
int closestHarmonic(float worldX, int harmonicCount, double logFrequencyTensionScale);

struct Readout {
    Buffer<const float> column;
    int firstColumnSize {};
    int midiKey {};
    int harmonic { -1 };
    bool magnitude { true };
    int phaseScale {};
    float amplitudeTension {};
};

// No value requests the original generic XY coordinate feedback. The selected
// column guard also makes a shorter ragged row safe before reading its sample.
std::optional<juce::String> coordinates(const Readout& input);

}
