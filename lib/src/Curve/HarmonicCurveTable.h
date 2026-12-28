#pragma once

#include "Curve.h"

// Shared by time-domain oscillators and their editors. Prepare before rendering.
class HarmonicCurveTable {
public:
    static const HarmonicCurveTable& get();
    HarmonicCurveTable(const HarmonicCurveTable&) = delete;
    HarmonicCurveTable& operator=(const HarmonicCurveTable&) = delete;

    float position(float sharpness) const {
        return (Curve::numCurvelets - 1) * (1.f - std::sqrt(1.f - jlimit(0.f, 1.f, sharpness)));
    }

    const float* row(int level, int index) const { return rows[level][index]; }
    const float* transfer() const { return weights; }

private:
    HarmonicCurveTable();

    float rows[Curve::resolutions][Curve::numCurvelets][2 * Curve::resolution] {};
    float weights[Curve::resolution] {};
};
