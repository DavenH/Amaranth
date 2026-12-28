#include <cmath>

#include <Util/Arithmetic.h>
#include <Util/Util.h>

#include "SpectrumPointerInteraction.h"

namespace SpectrumPointerInteraction {

int closestHarmonic(float worldX, int harmonicCount, double logFrequencyTensionScale) {
    if (harmonicCount <= 0) {
        return 0;
    }
    const float frequencyTension = harmonicCount * logFrequencyTensionScale;
    const float inverse = Arithmetic::invLogMapping(frequencyTension, worldX, true);
    return juce::jlimit(0, harmonicCount - 1, int(inverse * harmonicCount));
}

std::optional<juce::String> coordinates(const Readout& input) {
    if (!juce::isPositiveAndBelow(input.harmonic, input.firstColumnSize)
            || !juce::isPositiveAndBelow(input.harmonic, input.column.size())) {
        return std::nullopt;
    }
    juce::String value;
    if (input.magnitude) {
        const float amplitude = 2 * Arithmetic::invLogMapping(
                input.amplitudeTension * juce::MathConstants<float>::twoPi, input.column[input.harmonic]);
        value = Util::getDecibelString(amplitude);
    } else {
        const float scale = powf(2, input.phaseScale) * sqrtf(input.harmonic + 1);
        value = juce::String((input.column[input.harmonic] - 0.5f) * scale, 2) + juce::String(L"\u03c0");
    }
    const int displayKey = input.midiKey - 12;
    const float fundamental = juce::MidiMessage::getMidiNoteInHertz(displayKey);
    return "#" + juce::String(input.harmonic + 1) + " ("
            + juce::String(int(fundamental * (input.harmonic + 1))) + "Hz), " + value;
}

}
