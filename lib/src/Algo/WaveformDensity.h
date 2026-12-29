#pragma once

#include "Array/ScopedAlloc.h"

namespace Amaranth {

// Accumulate signed trace crossings in one display column, including fractional edges.
class WaveformDensity {
public:
    explicit WaveformDensity(int height, float y = 0.f, float span = 1.f);
    void clear() { differences.zero(); }
    void addTrace(Buffer<float> samples, float start, float end);
    int sampleRow(float sample) const {
        return row(juce::jlimit(top, bottom, 0.5f * (1.f - sample)));
    }
    Buffer<float> counts();
    static void normalize(Buffer<float> values);

private:
    int row(float position) const {
        return juce::jmin(levels.size() - 1, (int) ((position - top) * scale));
    }

    const float top;
    const float bottom;
    const float scale;
    ScopedAlloc<float> differences, levels;
};

// Add one channel to a column-major grid before normalizing. Output can be
// a tile within a longer source. Adjacent bins still contribute at its edges.
class PairedWaveformDensity {
public:
    explicit PairedWaveformDensity(int height, float y = 0.f, float span = 1.f);
    void addTrace(Buffer<float> samples, double firstSample, double step, Buffer<float> grid, float gain = 1.f);

private:
    void sampleColumn(Buffer<float> samples, double start, double end, float gain);

    const int rows;
    WaveformDensity negative, positive;
    ScopedAlloc<float> column, scaled;
};

}
