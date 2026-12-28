#include "HarmonicCurveTable.h"

namespace {
    constexpr double halfPi = MathConstants<double>::halfPi;

    // Integrate the analytic slope once at setup. In the last cell use
    // h = 1 - width * u² to resolve the corner as the triangle sharpens.
    double integrateCell(double start, double end, double r) {
        const bool last = end == 1.;
        const int steps = last ? 256 : 16;
        const double width = end - start;
        const double scale = 2. * std::atan(r);
        double sum = 0.;
        for (int i = 0; i <= steps; ++i) {
            const double u = double(i) / steps;
            const double h = last ? 1. - u * u * width : start + u * width;
            const double jacobian = last ? 2. * u : 1.;
            const double slope = std::atan2(2. * r * std::cos(halfPi * h), 1. - r * r);
            const int weight = i == 0 || i == steps ? 1 : (i % 2 == 0 ? 2 : 4);
            sum += weight * slope * jacobian;
        }
        return sum * width / (3. * steps * scale);
    }

    // Positions and their first derivatives agree at the midpoint, even
    // when the two ends use different strengths. The smallest derivative
    // is 1 - strength, attained at the control.
    double packedPhase(double u, double strength) {
        const double distance = u < 0.5 ? u : 1. - u;
        const double taper = 1. - 4. * distance * distance;
        const double shift = strength * distance * taper * taper;
        return u < 0.5 ? u - shift : u + shift;
    }

    struct Projection {
        int first;
        int second;
        float mix;
        float dx;
        float dy;
    };

    Projection projection(const Curve& curve, const Intercept& neighbour) {
        const auto& point = curve.b;
        if (point.padBefore || point.padAfter) {
            // A padded half stays at its control throughout the transfer.
            return { Curve::numCurvelets, Curve::numCurvelets, 0.f,
                    point.x - neighbour.x, point.y - neighbour.y };
        }

        const float row = (Curve::numCurvelets - 1) * (1.f - std::sqrt(1.f - point.shp));
        const int first = int(row);
        return { first, jmin(first + 1, Curve::numCurvelets - 1), row - first,
                point.x - curve.tp.d.x, point.y - curve.tp.d.y };
    }
}

const HarmonicCurveTable& HarmonicCurveTable::get() {
    static const HarmonicCurveTable instance;
    return instance;
}

HarmonicCurveTable::HarmonicCurveTable() {
    for (int g = 0; g < gridCount; ++g) {
        Grid& grid = grids[g];
        const double strength = (15. / 16.) * g / (gridCount - 1);
        double phases[halfSize + 1];
        for (int j = 0; j <= halfSize; ++j) {
            const double u = double(j) / halfSize;
            const double h = packedPhase(u, strength);
            phases[j] = h;
            grid.phase[j] = float(h);
            grid.offsets[Curve::numCurvelets][j] = float(h * h * (3. - 2. * h) * (1. - h));
        }

        for (int index = 0; index < Curve::numCurvelets; ++index) {
            const double t = double(index) / (Curve::numCurvelets - 1);
            const double r = t * (2. - t);
            double height = 0.;
            grid.offsets[index][0] = 0.f;
            for (int j = 1; j <= halfSize; ++j) {
                const double h = phases[j];
                if (index == 0) {
                    height = std::sin(halfPi * h) / halfPi;
                } else if (index == Curve::numCurvelets - 1) {
                    height = h;
                } else {
                    height += integrateCell(phases[j - 1], h, r);
                }
                // The smoothstep weight cancels its inverse in the curvelet.
                grid.offsets[index][j] = float(height - h);
            }
        }
    }
}

void HarmonicCurveTable::bakeSpan(
        const Curve& left, const Curve& right, float* waveX, float* waveY) const {
    const Projection start = projection(left, right.b);
    const Projection end = projection(right, left.b);
    const float dx = right.b.x - left.b.x;
    const float dy = right.b.y - left.b.y;
    const int step = halfSize / left.curveRes;

    // Both projections must use the same phase at each knot. Let each
    // control redistribute only its own half of the span.
    const auto bakeHalf = [&](float sharpness, int begin, int limit) {
        const float square = sharpness * sharpness;
        const float position = (gridCount - 1) * square * square * sharpness;
        const int index = jmin(int(position), gridCount - 2);
        const float mix = position - index;
        const Grid& lower = grids[index];
        const Grid& upper = grids[index + 1];
        const auto offset = [&](const Projection& p, int j) {
            const float a = lower.offsets[p.first][j];
            const float b = upper.offsets[p.first][j];
            const float lo = a + p.mix * (lower.offsets[p.second][j] - a);
            const float hi = b + p.mix * (upper.offsets[p.second][j] - b);
            return lo + mix * (hi - lo);
        };

        for (int i = begin; i < limit; ++i) {
            const int j = i * step;
            const float h = lower.phase[j] + mix * (upper.phase[j] - lower.phase[j]);
            const float a = offset(start, halfSize - j);
            const float b = offset(end, j);
            waveX[i] = left.b.x + dx * h + start.dx * a + end.dx * b;
            waveY[i] = left.b.y + dy * h + start.dy * a + end.dy * b;
        }
    };

    bakeHalf(left.b.shp, 0, left.curveRes / 2);
    bakeHalf(right.b.shp, left.curveRes / 2, left.curveRes);
}
