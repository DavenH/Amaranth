#pragma once

#include "Curve.h"

// Shared by time-domain oscillators and their editors. Prepare before rendering.
class HarmonicCurveTable {
public:
    static const HarmonicCurveTable& get();
    HarmonicCurveTable(const HarmonicCurveTable&) = delete;
    HarmonicCurveTable& operator=(const HarmonicCurveTable&) = delete;

    void bakeSpan(const Curve& left, const Curve& right, float* waveX, float* waveY) const;

private:
    HarmonicCurveTable();

    static constexpr int halfSize = Curve::resolution / 2;
    static constexpr int gridCount = 17;

    struct Grid {
        float phase[halfSize + 1];
        // The extra row holds the transfer for a stationary guide endpoint.
        float offsets[Curve::numCurvelets + 1][halfSize + 1];
    };

    Grid grids[gridCount];
};
