#pragma once

#include <array>

#include "JuceHeader.h"

namespace CornerResizePresentation {

inline constexpr int windowSize = 18;

struct Stroke {
    juce::Line<float> line;
    juce::Colour ink;
};

struct Frame {
    float thickness {};
    std::array<Stroke, 8> strokes;
};

Frame frame(int width, int height);
void paint(juce::Graphics& graphics, const Frame& frame);
// Fixed artwork raster preparation over transparent pixels, never a Component capture.
juce::Image rasterImage(int width, int height, float scale = 1.f);

}
