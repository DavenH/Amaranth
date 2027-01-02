#include <Array/ScopedAlloc.h>

#include "TailEnvelope.h"

namespace Effects {

using namespace juce;

bool TailEnvelope::unity() const {
    return std::all_of(points.begin(), points.end(), [](const TailPoint& p) { return p.db == 0; });
}

float TailEnvelope::ordinate(float db) const {
    return mode == Mode::Log ? db : Decibels::decibelsToGain(db);
}

float TailEnvelope::decibels(float y) const {
    return mode == Mode::Log ? y : Decibels::gainToDecibels(y, -48.f);
}

void TailEnvelope::apply(AudioBuffer<float>& impulse) const {
    if (unity()) {
        return;
    }
    const int frames = impulse.getNumSamples();
    ScopedAlloc<float> gains(frames);
    const int onset = roundToInt(points.front().time * frames);
    gains.zero(onset);
    int start = onset;
    for (size_t i = 1; i < points.size(); ++i) {
        const auto& a = points[i - 1];
        const auto& b = points[i];
        const int end = roundToInt(b.time * frames);
        const int count = end - start;
        if (count <= 0) {
            continue;
        }
        auto segment = gains.section(start, count);
        const float from = ordinate(a.db);
        const float to = ordinate(b.db);
        if (a.bend.straight()) {
            segment.ramp(from, (to - from) / count);
        } else {
            for (int sample = 0; sample < count; ++sample) {
                segment[sample] = jmap((float) a.bend.value((double) sample / count), from, to);
            }
        }
        start = end;
    }
    if (mode == Mode::Log) {
        gains.offset(onset).mul(std::log(10.f) / 20.f).exp();
    }
    for (int c = 0; c < impulse.getNumChannels(); ++c) {
        Buffer<float>(impulse, c).mul(gains);
    }
}

ValueTree TailEnvelope::save() const {
    ValueTree tree("Tail", { { "mode", (int) mode } });
    for (const auto& p : points) {
        tree.appendChild(ValueTree("Knot", { { "time", p.time }, { "db", p.db }, { "anchor", p.anchor },
                { "x", p.bend.elbow.x }, { "y", p.bend.elbow.y }, { "sharpness", p.bend.sharpness },
                { "weight", p.bend.weight } }), nullptr);
    }
    return tree;
}

TailEnvelope TailEnvelope::load(const ValueTree& tree) {
    TailEnvelope result;
    if (!tree.isValid()) {
        result.mode = Mode::Natural;
        return result;
    }
    return load(tree, {});
}

TailEnvelope TailEnvelope::load(const ValueTree& tree, TailEnvelope fallback) {
    const int anchors = (int) fallback.points.size();
    if (tree.getNumChildren() > 128) {
        return fallback;
    }
    TailEnvelope result;
    result.mode = (Mode) jlimit(0, 2, (int) tree["mode"]);
    result.points.clear();
    int expected = 0;
    for (auto knot : tree) {
        TailPoint p { knot["time"], knot["db"], knot["anchor"] };
        const double x = knot["x"];
        const double y = knot["y"];
        const double sharpness = knot["sharpness"];
        const double weight = knot["weight"];
        if (!(p.time >= 0 && p.time <= 1 && p.db >= -48 && p.db <= 24
                && x >= 0 && x <= 1 && y >= 0 && y <= 1 && sharpness >= 0 && sharpness <= 1
                && weight >= 1 && weight <= Amaranth::ControlBend::maximumWeight)
                || (!result.points.empty() && p.time <= result.points.back().time)
                || (p.anchor != -1 && p.anchor != expected)) {
            return fallback;
        }
        if (p.anchor >= 0) {
            ++expected;
        }
        p.bend = { { x, y }, sharpness };
        p.bend.weight = weight;
        result.points.push_back(p);
    }
    if (expected != anchors || result.points.front().time != 0 || result.points.front().anchor != 0
            || result.points.back().time != 1 || result.points.back().anchor != anchors - 1) {
        return fallback;
    }
    return result;
}

}
