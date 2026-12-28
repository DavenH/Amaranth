#pragma once

#include <Array/ScopedAlloc.h>

// Owned display products retain prepared samples across view/engine teardown.
// Construction copies mature results; it performs no IR design or filtering.
class IrModellerGraphicProduct {
public:
    IrModellerGraphicProduct(Buffer<float> impulse, Buffer<float> magnitudes);
    Buffer<float> impulse() const { return impulseSamples; }
    Buffer<float> magnitudes() const { return magnitudeSamples; }

private:
    ScopedAlloc<float> impulseSamples;
    ScopedAlloc<float> magnitudeSamples;
};

class IrModellerWaveProduct {
public:
    explicit IrModellerWaveProduct(Buffer<float> samples);
    Buffer<float> samples() const { return waveSamples; }

private:
    ScopedAlloc<float> waveSamples;
};
