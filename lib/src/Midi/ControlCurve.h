#pragma once

#include <cmath>

#include "Midi/Sequence.h"

namespace Amaranth::ControlCurve {

constexpr double limit = 8.;
constexpr double skewLimit = 0.8;

// Positive skew delays the rise or fall. Negating skew gives the inverse map.
inline double warp(double t, double skew) {
    return t * (1. - skew) / (1. + skew * (1. - 2. * t));
}

// Normalised exponential, with the exact linear limit for older projects.
inline double fraction(double progress, double bend, double skew = 0.) {
    if (skew != 0.) {
        progress = warp(progress, skew);
    }
    return bend == 0. ? progress : std::expm1(progress * bend) / std::expm1(bend);
}

inline int value(const PresetMidiControl& first, const PresetMidiControl& second, double time) {
    const double span = second.timeSeconds - first.timeSeconds;
    if (span <= 0. || time <= first.timeSeconds) {
        return first.value;
    }
    const double t = juce::jmin(1., (time - first.timeSeconds) / span);
    return juce::roundToInt(first.value + (second.value - first.value) * fraction(t, first.curve, first.skew));
}

inline void append(juce::Path& path, juce::Point<float> end, double bend, double skew) {
    const auto start = path.getCurrentPosition();
    if ((bend != 0. || skew != 0.) && end.x > start.x && end.y != start.y) {
        // Bound tessellation even for segments spanning far outside the viewport.
        const int steps = juce::jlimit(8, 96, juce::roundToInt(std::abs(end.y - start.y) * 0.5f));
        for (int i = 1; i < steps; ++i) {
            const double t = (double) i / steps;
            path.lineTo(start.x + (end.x - start.x) * (float) warp(t, -skew),
                    start.y + (end.y - start.y) * (float) fraction(t, bend));
        }
    }
    path.lineTo(end);
}

}
