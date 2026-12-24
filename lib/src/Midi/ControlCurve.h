#pragma once

#include <cmath>

#include "Midi/Sequence.h"

namespace Amaranth::ControlCurve {

constexpr double limit = 8.;

// Normalised exponential, with the exact linear limit for older projects.
inline double fraction(double progress, double bend) {
    return bend == 0. ? progress : std::expm1(progress * bend) / std::expm1(bend);
}

inline void append(juce::Path& path, juce::Point<float> end, double bend) {
    const auto start = path.getCurrentPosition();
    if (bend != 0. && end.x > start.x && end.y != start.y) {
        // Bound tessellation even for segments spanning far outside the viewport.
        const int steps = juce::jlimit(8, 96, juce::roundToInt(std::abs(end.y - start.y) * 0.5f));
        for (int i = 1; i < steps; ++i) {
            const double t = (double) i / steps;
            path.lineTo(start.x + (end.x - start.x) * (float) t,
                    start.y + (end.y - start.y) * (float) fraction(t, bend));
        }
    }
    path.lineTo(end);
}

}
