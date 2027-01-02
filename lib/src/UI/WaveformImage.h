#pragma once

#include <JuceHeader.h>
#include "Array/Buffer.h"
#include "SpectrumHistory.h"

namespace Amaranth {

struct WaveformImage {
    static constexpr int shadowSpread = 1;
    static constexpr float blurRadius = 2.5f;
    static constexpr int kernelRadius = (int) (blurRadius + 0.5f);
    static constexpr int shadowMargin = shadowSpread + kernelRadius;

    static std::vector<float> density(Buffer<float>, int width, int height, float y = 0.f, float span = 1.f);
    static juce::Image colour(const std::vector<float>&, int, int, const DensityColours&, bool);
    static juce::Image monochrome(Buffer<float>, int width, int height, juce::Colour ink,
            float y = 0.f, float span = 1.f);
    static juce::Image live(Buffer<float>, int width, int height, bool transparent);
    static juce::Image shadow(const juce::Image& coverage, float scale);
};

}
