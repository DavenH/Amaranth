#pragma once

#include "Array/ScopedAlloc.h"

namespace Amaranth {

// Accumulate signed trace crossings in one display column, including fractional edges.
class WaveformDensity {
public:
    explicit WaveformDensity(int height, float y = 0.f, float span = 1.f);
    void clear() { differences.zero(); }
    void addTrace(Buffer<float> samples, float start, float end);
    Buffer<float> counts();
    static void normalize(Buffer<float> values);

private:
    const float top;
    const float bottom;
    const float scale;
    ScopedAlloc<float> differences, levels;
};

}
