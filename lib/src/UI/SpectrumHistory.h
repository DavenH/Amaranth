#pragma once

#include "Algo/StreamingStft.h"

namespace Amaranth {

class SpectrumHistory {
public:
    struct Settings {
        int rows = 72;
        int columns = 4096;
        float lowHz = 31.f;
        float highHz = 20000.f;
        float rangeDb = 84.f;
    };

    SpectrumHistory(const StreamingStft& stream, double sampleRate, Settings settings);

    void append(juce::int64 end, Buffer<float> power, bool reset);
    // Returns changed x intervals in the cached image, including expired history.
    juce::RectangleList<int> update(double firstSample, double samplesPerPixel, int width);
    const juce::Image& image() const { return raster; }

private:
    int xAt(juce::int64 sample) const;
    void render(juce::Rectangle<int> area);

    const Settings settings;
    const int hop;
    const int centreOffset;
    std::vector<juce::Range<int>> bands;
    ScopedAlloc<float> levels;
    std::vector<juce::uint16> history;
    std::vector<juce::uint16> peak;
    juce::Image raster;
    double origin = 0.;
    double scale = 0.;
    juce::int64 endSample = 0;
    int count = 0;
    int head = 0;
    int pending = 0;
    int expired = 0;
    bool rebuild = true;
};

}
