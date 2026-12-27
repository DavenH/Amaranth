#pragma once

#include <cmath>

#include "Midi/Sequence.h"

namespace Amaranth::ControlCurve {

inline double interpolatedValue(const PresetMidiControl& first, const PresetMidiControl& second, double time) {
    const double span = second.timeSeconds - first.timeSeconds;
    if (span <= 0. || time <= first.timeSeconds) {
        return first.value;
    }
    const double t = juce::jmin(1., (time - first.timeSeconds) / span);
    const double progress = first.bend.value(t);
    return first.value + (second.value - first.value) * progress;
}

inline int value(const PresetMidiControl& first, const PresetMidiControl& second, double time) {
    return juce::roundToInt(interpolatedValue(first, second, time));
}

inline void append(juce::Path& path, juce::Point<float> end, const ControlBend& shape) {
    const auto start = path.getCurrentPosition();
    const auto delta = end - start;
    if (!shape.straight() && delta.x > 0.f && delta.y != 0.f) {
        // Parametric drawing avoids an inverse per vertex. A subpixel-wide
        // segment is already within one pixel of its chord.
        const float span = juce::jmin(delta.x, std::abs(delta.y));
        const int steps = span < 1.f ? 1 : juce::jlimit(8, 96, juce::roundToInt(span * 0.5f));
        for (int i = 1; i < steps; ++i) {
            const auto p = shape.at((double) i / steps);
            path.lineTo(start.x + delta.x * (float) p.x, start.y + delta.y * (float) p.y);
        }
    }
    path.lineTo(end);
}

inline void append(juce::Path& path, juce::Point<float> end, const PresetMidiControl& point) {
    append(path, end, point.bend);
}

}
