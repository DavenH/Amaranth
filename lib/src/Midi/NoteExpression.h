#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <vector>

namespace Amaranth {

struct NoteExpression {
    using Point = juce::Point<float>;

    std::vector<Point> bends;
    float slideStart = 0.5f;
    int slide = 0;
    int range = 2;
    float start = 0.f;
    float end = 1.f;

    bool empty() const { return slide == 0 && bends.empty(); }
    bool operator==(const NoteExpression& other) const {
        return bends == other.bends && slideStart == other.slideStart && slide == other.slide
                && range == other.range && start == other.start && end == other.end;
    }

    float source(float fraction) const { return start + fraction * (end - start); }
    float local(float time) const { return (time - start) / (end - start); }

    static float smooth(float x) {
        x = juce::jlimit(0.f, 1.f, x);
        return x * x * (3.f - 2.f * x);
    }

    float slideAt(float time) const {
        return slide * smooth((time - slideStart) / ((1.f - slideStart) * .83f));
    }

    float pitchAt(float time) const {
        const auto it = std::lower_bound(bends.begin(), bends.end(), time,
                [](Point point, float t) { return point.x < t; });
        const Point a = it == bends.begin() ? Point() : *std::prev(it);
        const Point b = it == bends.end() ? Point(1.f, 0.f) : *it;
        const float bend = a.y + (b.y - a.y) * smooth((time - a.x) / (b.x - a.x));
        return juce::jlimit(-(float) range, (float) range, slideAt(time) + bend);
    }
};

}
