#pragma once

#include <algorithm>
#include <optional>

#include "Midi/ControlCurve.h"

namespace Amaranth::ControlCurve {

// Source arrays keep their event order, which need not be chronological.
// A change affects both adjacent segments, including a held end of the lane.
using Controls = juce::Span<const PresetMidiControl>;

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
    if (previous.size() != current.size()) {
        return window;
    }
    std::optional<juce::Range<double>> changed;
    for (size_t i = 0; i < current.size(); ++i) {
        const auto& a = previous[i];
        const auto& b = current[i];
        if (a.controller != b.controller) {
            return window;
        }
        if (a.timeSeconds != b.timeSeconds || a.value != b.value || a.curve != b.curve) {
            auto span = juce::Range<double>::between(a.timeSeconds, b.timeSeconds);
            changed = changed ? changed->getUnionWith(span) : span;
        }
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
