#pragma once

#include <JuceHeader.h>

namespace Amaranth {

// Offline, peak-normalized views of the same complete mono/stereo sample interval.
struct SignalPreview {
    juce::Image density;
    juce::Image spectrum;

    static SignalPreview render(const juce::AudioBuffer<float>& audio, double rate, int width, int rows);
};

}
