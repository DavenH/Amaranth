#pragma once

#include <algorithm>
#include <map>
#include <vector>

#include "Automation/ControlBend.h"

namespace Amaranth {

struct NoteCurve {
    struct Knot {
        float time;
        float pitch;
        ControlBend bend;

        bool operator==(const Knot& other) const {
            return time == other.time && pitch == other.pitch && bend == other.bend;
        }
    };

    // Nonempty curves include both source endpoints, even across clip trims.
    std::vector<Knot> points;
    int range = 2;
    float start = 0.f;
    float end = 1.f;

    bool empty() const { return points.empty(); }
    bool operator==(const NoteCurve& other) const {
        return points == other.points && range == other.range && start == other.start && end == other.end;
    }

    float source(float fraction) const { return start + fraction * (end - start); }
    float local(float time) const { return (time - start) / (end - start); }

    float pitchAt(float time) const {
        if (empty()) {
            return 0.f;
        }
        const auto next = std::lower_bound(points.begin(), points.end(), time,
                [](const Knot& point, float t) { return point.time < t; });
        if (next == points.begin() || next == points.end()) {
            return next == points.begin() ? points.front().pitch : points.back().pitch;
        }
        const auto& a = *std::prev(next);
        const auto t = (time - a.time) / (next->time - a.time);
        return a.pitch + (next->pitch - a.pitch) * (float) a.bend.value(t);
    }

    // Split without changing the sound when a point is inserted on a curve.
    int insert(float time) {
        const auto it = std::lower_bound(points.begin(), points.end(), time,
                [](const Knot& point, float t) { return point.time < t; });
        const int index = (int) (it - points.begin());
        if (it == points.begin() || it == points.end() || it->time == time) {
            return juce::jmin(index, (int) points.size() - 1);
        }
        auto& a = *std::prev(it);
        const double t = (time - a.time) / (it->time - a.time);
        const Knot point { time, pitchAt(time), a.bend.retained(t, 1.) };
        a.bend = a.bend.retained(0., t);
        points.insert(it, point);
        return index;
    }
};

struct NoteExpression : NoteCurve {
    // Values are bipolar offsets for utilities and normalized MIDI values for CCs.
    std::map<int, NoteCurve> modulation;

    bool hasExpression() const { return !empty() || !modulation.empty(); }
    bool operator==(const NoteExpression& other) const {
        return NoteCurve::operator==(other) && modulation == other.modulation;
    }
};

}
