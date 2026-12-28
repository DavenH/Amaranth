#pragma once

#include <cmath>

#include "Automation/CurveSegment.h"
#include "Midi/Sequence.h"

namespace Amaranth::ControlCurve {

inline int value(const PresetMidiControl& first, const PresetMidiControl& second, double time) {
    const double span = second.timeSeconds - first.timeSeconds;
    if (span <= 0. || time <= first.timeSeconds) {
        return first.value;
    }
    const double t = juce::jmin(1., (time - first.timeSeconds) / span);
    const double progress = first.bend.value(t);
    return juce::roundToInt(first.value + (second.value - first.value) * progress);
}

inline void append(juce::Path& path, juce::Point<float> end, const PresetMidiControl& point) {
    append(path, end, point.bend);
}

}
