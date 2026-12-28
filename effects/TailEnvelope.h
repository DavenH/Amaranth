#pragma once

#include <Automation/CurveSegment.h>

namespace Effects {

struct TailPoint {
    double time;
    float db;
    int anchor = -1;
    Amaranth::ControlBend bend;

    bool operator==(const TailPoint& other) const {
        return time == other.time && db == other.db && anchor == other.anchor && bend == other.bend;
    }
};

struct TailEnvelope {
    enum class Mode { Log, Linear, Natural };

    Mode mode = Mode::Log;
    std::vector<TailPoint> points { { 0, 0, 0 }, { 0.25, -10, 1 }, { 1, -40, 2 } };

    bool unity() const;
    float ordinate(float db) const;
    float decibels(float ordinate) const;
    void apply(juce::AudioBuffer<float>& impulse) const;
    juce::ValueTree save() const;
    static TailEnvelope flat() { return { Mode::Log, { { 0, 0, 0 }, { 1, 0, 1 } } }; }
    static TailEnvelope load(const juce::ValueTree& tree, TailEnvelope fallback);
    static TailEnvelope load(const juce::ValueTree& tree);
};

}
