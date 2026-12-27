#pragma once

#include <algorithm>
#include <optional>

#include "Midi/ControlCurve.h"

namespace Amaranth::ControlCurve {

constexpr float gripWidth = 32.f;

inline juce::Point<float> grip(juce::Point<float> start, juce::Point<float> end, const PresetMidiControl& point) {
    const auto span = end - start;
    const auto position = [&](ControlBend::Point p) {
        return start + span * juce::Point<float>((float) p.x, (float) p.y);
    };
    const auto mark = position(point.bend.grip());
    const bool nearStart = mark.getDistanceSquaredFrom(start) < 144.f;
    if (!nearStart && mark.getDistanceSquaredFrom(end) >= 144.f) {
        return mark;
    }
    // Stop on the 12 px endpoint circle. Clamping just x here made the
    // grip jump along steep legs when it crossed the circle.
    const auto endpoint = nearStart ? start : end;
    double low = 0.;
    double high = 1.;
    for (int i = 0; i < 20; ++i) {
        const double t = (low + high) * 0.5;
        const bool inside = position(point.bend.at(t)).getDistanceSquaredFrom(endpoint) < 144.f;
        if (inside == nearStart) {
            low = t;
        } else {
            high = t;
        }
    }
    return position(point.bend.at((low + high) * 0.5));
}

// Source arrays keep their event order, which need not be chronological.
// A change affects both adjacent segments, including a held end of the lane.
using Controls = juce::Span<const PresetMidiControl>;

inline bool samePoint(const PresetMidiControl& a, const PresetMidiControl& b) {
    return a.controller == b.controller && a.timeSeconds == b.timeSeconds
            && a.value == b.value && a.bend == b.bend;
}

inline juce::Range<double> neighbouringSpan(Controls points, juce::Range<double> changed,
        juce::Range<double> window) {
    auto start = window.getStart();
    auto end = window.getEnd();
    for (const auto& point : points) {
        if (point.timeSeconds < changed.getStart()) {
            start = juce::jmax(start, point.timeSeconds);
        } else if (point.timeSeconds > changed.getEnd()) {
            end = juce::jmin(end, point.timeSeconds);
        }
    }
    return { window.clipValue(start), window.clipValue(end) };
}

inline std::optional<juce::Range<double>> changedSpan(Controls previous, Controls current,
        juce::Range<double> window) {
    if (previous.empty() != current.empty()) {
        return window;
    }
    // Insertions and removals shift the indices of the unchanged suffix.
    // Match it from the end without sorting either source array.
    auto oldEnd = previous.size();
    auto newEnd = current.size();
    if (oldEnd != newEnd) {
        while (oldEnd && newEnd && samePoint(previous[oldEnd - 1], current[newEnd - 1])) {
            --oldEnd;
            --newEnd;
        }
    }
    std::optional<juce::Range<double>> changed;
    const auto include = [&](double time) {
        changed = changed ? changed->getUnionWith(time) : juce::Range<double>(time, time);
    };
    const auto common = juce::jmin(oldEnd, newEnd);
    for (size_t i = 0; i < common; ++i) {
        const auto& a = previous[i];
        const auto& b = current[i];
        if (a.controller != b.controller) {
            return window;
        }
        if (!samePoint(a, b)) {
            include(a.timeSeconds);
            include(b.timeSeconds);
        }
    }
    for (size_t i = common; i < oldEnd; ++i) {
        include(previous[i].timeSeconds);
    }
    for (size_t i = common; i < newEnd; ++i) {
        include(current[i].timeSeconds);
    }
    if (changed) {
        return neighbouringSpan(current, *changed, window);
    }
    return {};
}

// JUCE stroke tessellation depends on the path origin. Use the same paths
// for full and partial paints, even on steep, densely sampled curves.
constexpr int stripWidth = 64;

inline juce::Range<int> paintColumns(juce::Range<int> dirty, int width) {
    const auto columns = dirty.getIntersectionWith({ 0, width });
    if (columns.isEmpty()) {
        return {};
    }
    return { columns.getStart() / stripWidth * stripWidth,
            juce::jmin(width, ((columns.getEnd() + stripWidth - 1) / stripWidth) * stripWidth) };
}

template<typename Draw>
void paintStrips(juce::Graphics& graphics, Draw draw) {
    const auto clip = graphics.getClipBounds();
    const int left = (int) std::floor((double) clip.getX() / stripWidth) * stripWidth;
    for (int x = left; x < clip.getRight(); x += stripWidth) {
        juce::Graphics::ScopedSaveState save(graphics);
        if (graphics.reduceClipRegion(x, clip.getY(), stripWidth, clip.getHeight())) {
            draw(x, x + stripWidth);
        }
    }
}

// Include the two endpoints of every segment that crosses the paint clip.
// Use the original endpoints for tessellation, even far outside the viewport.
template<typename Vertices, typename Time>
juce::Range<size_t> visibleVertices(const Vertices& vertices, double left, double right, Time time) {
    auto first = std::lower_bound(vertices.begin(), vertices.end(), left,
            [&](const auto& vertex, double t) { return time(vertex) < t; });
    auto last = std::upper_bound(first, vertices.end(), right,
            [&](double t, const auto& vertex) { return t < time(vertex); });
    if (first != vertices.begin()) {
        --first;
    }
    if (last != vertices.end()) {
        ++last;
    }
    return { (size_t) (first - vertices.begin()), (size_t) (last - vertices.begin()) };
}

}
