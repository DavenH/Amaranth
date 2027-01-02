#pragma once

#include "Automation/ControlBend.h"

namespace Amaranth::ControlCurve {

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

constexpr float gripWidth = 32.f;

inline bool hasGrip(juce::Point<float> a, juce::Point<float> b) {
    return b.x - a.x >= gripWidth && a.y != b.y;
}

inline bool resetGrip(const juce::MouseEvent& event) {
    return event.mods.isPopupMenu() || event.getNumberOfClicks() > 1;
}

template<class DrawDot>
void drawGrip(bool active, DrawDot&& drawDot) {
    const float size = active ? 10.f : 7.f;
    drawDot(size + 2.5f, false);
    drawDot(size, true);
    drawDot(size - 4.f, false);
}

inline void paintGrip(juce::Graphics& g, juce::Point<float> centre, juce::Colour ink,
        juce::Colour background, bool active) {
    drawGrip(active, [&](float diameter, bool foreground) {
        g.setColour(foreground ? ink : background);
        g.fillEllipse(juce::Rectangle<float>(diameter, diameter).withCentre(centre));
    });
}

inline juce::Point<float> grip(juce::Point<float> start, juce::Point<float> end, const ControlBend& bend) {
    const auto span = end - start;
    const auto position = [&](ControlBend::Point p) {
        return start + span * juce::Point<float>((float) p.x, (float) p.y);
    };
    const auto mark = position(bend.grip());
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
        const bool inside = position(bend.at(t)).getDistanceSquaredFrom(endpoint) < 144.f;
        if (inside == nearStart) {
            low = t;
        } else {
            high = t;
        }
    }
    return position(bend.at((low + high) * 0.5));
}

enum class Hit { None, Curve, Grip };

inline bool hitGrip(juce::Point<float> centre, juce::Point<float> position) {
    return position.getDistanceFrom(centre) <= 10.f;
}

inline bool hitGrip(juce::Point<float> a, juce::Point<float> b, const ControlBend& bend, juce::Point<float> position) {
    return hasGrip(a, b) && position.x >= a.x && position.x <= b.x
            && hitGrip(grip(a, b, bend), position);
}

inline Hit hitSegment(juce::Point<float> a, juce::Point<float> b, const ControlBend& bend, juce::Point<float> position) {
    if (a.y == b.y || a.x >= b.x || position.x < a.x || position.x > b.x) {
        return Hit::None;
    }
    if (hitGrip(a, b, bend, position)) {
        return Hit::Grip;
    }
    juce::Path path;
    path.startNewSubPath(a);
    append(path, b, bend);
    juce::Point<float> nearest;
    path.getNearestPoint(position, nearest);
    return nearest.getDistanceFrom(position) <= 5.f ? Hit::Curve : Hit::None;
}

inline ControlBend dragBend(const ControlBend& original, juce::Point<double> span,
        juce::Point<float> delta, double sharpness) {
    const auto moved = original.moved({ delta.x / span.x, delta.y / span.y });
    return moved.sharpness == sharpness ? moved : moved.withSharpness(sharpness);
}

inline bool dragSegment(ControlBend& bend, const ControlBend& original, juce::Point<double> span,
        juce::Point<float> delta, bool dragging) {
    if (span.x <= 0. || span.y == 0. || (!dragging && delta.getDistanceSquaredFromOrigin() < 4.f)) {
        return false;
    }
    bend = dragBend(original, span, delta, bend.sharpness);
    return true;
}

inline bool sharpnessWheel(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
    return !event.mods.isShiftDown() && !wheel.isInertial && std::abs(wheel.deltaY) > std::abs(wheel.deltaX);
}

inline ControlBend scrollBend(const ControlBend& bend, float delta) {
    return bend.withSharpness(bend.sharpness + 0.4 * delta);
}

// The client owns capture and publication. Every drag uses the original
// segment, including after wheel edits or a rejected candidate.
struct BendGesture {
    ControlBend original;
    juce::Point<double> span;
    bool dragging {};

    bool move(ControlBend& candidate, juce::Point<float> delta, bool fine = false) {
        dragging = dragSegment(candidate, original, span, fine ? delta * 0.1f : delta, dragging);
        return dragging;
    }

    ControlBend scroll(const ControlBend& current, float delta) {
        dragging = true;
        return scrollBend(current, delta);
    }
};

}
