#pragma once

#include "../Array/Buffer.h"

class GuideCurveProvider {
public:
    enum { tableSize = 0x2000 };

    struct NoiseContext {
        int noiseSeed;
        short vertOffset, phaseOffset;

        NoiseContext() : noiseSeed(0), vertOffset(0), phaseOffset(0) {}
    };

    // Hold across complete renders and the lifetime of borrowed tables, not per sample.
    class ScopedAccess {
    public:
        explicit ScopedAccess(GuideCurveProvider* provider);
        ~ScopedAccess();

        ScopedAccess(const ScopedAccess&) = delete;
        ScopedAccess& operator=(const ScopedAccess&) = delete;

    private:
        GuideCurveProvider* provider;
    };

    // Render entry points may nest; mutable providers must support recursive access.
    virtual void beginAccess() {}
    virtual void endAccess() {}

    virtual float getTableValue(int guideIndex, float progress, const NoiseContext& context) = 0;
    virtual void sampleDownAddNoise(int index, Buffer<float> dest, const NoiseContext& context) = 0;
    virtual void sampleScaled(
            int index, Buffer<float> dest, const NoiseContext& context, float gain) {
        sampleDownAddNoise(index, dest, context);
        dest.mul(gain);
    }
    virtual Buffer<Float32> getTable(int index) = 0;
    virtual int getTableDensity(int index) = 0;
};