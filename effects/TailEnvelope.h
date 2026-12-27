#pragma once

#include <Automation/CurveSegment.h>

namespace Effects {

struct TailPoint {
    double time;
    float db;
    int anchor = -1;
    Amaranth::ControlBend bend;
};

struct TailEnvelope {
    enum class Mode { Log, Linear, Natural };

    Mode mode = Mode::Log;
    std::vector<TailPoint> points { { 0, 0, 0 }, { 0.25, -10, 1 }, { 1, -40, 2 } };

    float ordinate(float db) const;
    float decibels(float ordinate) const;
    void apply(juce::AudioBuffer<float>& impulse) const;
    juce::ValueTree save() const;
    static TailEnvelope load(const juce::ValueTree& tree);
};

}
