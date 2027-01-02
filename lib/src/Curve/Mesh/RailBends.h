#pragma once

#include <array>

#include <Automation/ControlBend.h>
#include "Vertex.h"

// A cube owns one pair per morph axis. Equal shapes share the inverse solve.
struct RailBend {
    Amaranth::ControlBend phase;
    Amaranth::ControlBend amplitude;

    // A flat rail has no endpoint difference to scale a bend. Retain its
    // displacement explicitly so a later endpoint edit does not erase it.
    static constexpr float lift = 0.25f;
    bool phaseLift {};
    bool amplitudeLift {};

    bool operator==(const RailBend& other) const;
    float phaseDepth() const { return phaseLift ? lift : 0.f; }
    float amplitudeDepth() const { return amplitudeLift ? lift : 0.f; }
    bool straight() const { return phase.straight() && amplitude.straight(); }
    void interpolate(int axis, float position, const Vertex& a, const Vertex& b, Vertex& result) const;
};

class RailBends {
public:
    bool operator==(const RailBends& other) const { return bends == other.bends; }
    const RailBend& at(int axis) const;
    void set(int axis, const RailBend& bend);
    bool empty() const;
    juce::var writeJSON() const;
    bool readJSON(const juce::var& data);

private:
    static size_t index(int axis);
    std::array<RailBend, 3> bends;
};
