#include "HarmonicCurveTable.h"

namespace {
    constexpr int halfSize = Curve::resolution / 2;
    constexpr double halfPi = MathConstants<double>::halfPi;

    constexpr double smoothstep(double h) {
        return h * h * (3. - 2. * h);
    }

    // Integrate the analytic slope once at setup. The steepest change is
    // confined to the last cell as the triangle approaches a sharp corner.
    double integrateCell(int cell, double r) {
        const int steps = cell == halfSize ? 256 : 16;
        const double width = 1. / (halfSize * steps);
        const double start = double(cell - 1) / halfSize;
        const double scale = 2. * std::atan(r);
        double sum = 0.;
        for (int i = 0; i <= steps; ++i) {
            // In the last cell use h = 1 - u² / halfSize to resolve the corner.
            const double u = double(i) / steps;
            const double h = cell == halfSize ? 1. - u * u / halfSize : start + i * width;
            const double jacobian = cell == halfSize ? 2. * u : 1.;
            const double slope = std::atan2(2. * r * std::cos(halfPi * h), 1. - r * r);
            const int weight = i == 0 || i == steps ? 1 : (i % 2 == 0 ? 2 : 4);
            sum += weight * slope * jacobian;
        }
        return sum * width / (3. * scale);
    }

    void buildRow(float* row, int index) {
        // Concentrate rows near the sharp end, where the peak changes fastest.
        const double t = double(index) / (Curve::numCurvelets - 1);
        const double r = t * (2. - t);
        double height = 0.;
        for (int j = 1; j <= halfSize; ++j) {
            const double h = double(j) / halfSize;
            if (index == 0) {
                height = std::sin(halfPi * h) / halfPi;
            } else if (index == Curve::numCurvelets - 1) {
                height = h;
            } else {
                height += integrateCell(j, r);
            }

            // Invert the transfer against a straight neighbouring triplet.
            // At h=0 both coordinates have limit zero, supplied by initialization.
            const float v = float(h + (height - h) / smoothstep(h));
            row[j] = float(h * 0.5);
            row[Curve::resolution - j] = 1.f - row[j];
            row[Curve::resolution + j] = v;
            row[2 * Curve::resolution - j] = v;
        }
    }
}

const HarmonicCurveTable& HarmonicCurveTable::get() {
    static const HarmonicCurveTable instance;
    return instance;
}

HarmonicCurveTable::HarmonicCurveTable() {
    for (int i = 0; i < Curve::resolution; ++i) {
        weights[i] = float(smoothstep(double(i) / Curve::resolution));
    }
    for (int index = 0; index < Curve::numCurvelets; ++index) {
        buildRow(rows[0][index], index);
        for (int level = 1; level < Curve::resolutions; ++level) {
            const int size = Curve::resolution >> level;
            for (int i = 0; i < 2 * size; ++i) {
                rows[level][index][i] = rows[0][index][i << level];
            }
        }
    }
}
