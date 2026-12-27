#pragma once

#include <Audio/CycleDsp/CompressorCurve.h>

namespace Amaranth {

struct CompressorTransfer {
    CompressorTransfer(juce::Rectangle<float> bounds, float threshold, float ratio,
            float makeup, float width = 0, ControlBend bend = {});

    juce::Rectangle<float> bounds;
    float makeup;
    CycleDsp::CompressorCurve curve;

    juce::Point<float> responseAt(float input) const;
    juce::Point<float> point(float input, float output) const;
    juce::Point<float> knee() const;
    juce::Point<float> end() const;
    juce::Path response() const;
};

}
