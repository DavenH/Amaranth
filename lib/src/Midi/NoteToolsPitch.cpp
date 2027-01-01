#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

using namespace juce;

NoteTools::Point NoteTools::position(const NoteExpression& shape, Area area, const NoteExpression::Knot& knot) {
    return area.getRelativePoint(shape.local(knot.time), .5f - knot.pitch);
}

NoteTools::PitchHit NoteTools::pitchHit(Point p) const {
    if (!editor.noteGrid().contains(p)) {
        return {};
    }
    // Points take precedence over grips, then segments and note bodies.
    // Only Pitch exposes implicit endpoints on notes without a curve.
    PitchHit hit;
    float nearest = 7.f;
    for (int i = (int) editor.sequence.notes.size() - 1; i >= 0; --i) {
        const auto& n = editor.sequence.notes[i];
        const auto& shape = n.expression;
        if (shape.empty() && mode != Pitch) {
            continue;
        }
        const auto area = editor.noteBounds(n);
        if (p.x < area.getX() - nearest || p.x > area.getRight() + nearest) {
            continue;
        }
        const auto point = [&](Point at, int j) {
            const float distance = p.getDistanceFrom(at);
            const float dx = std::abs(p.x - at.x);
            if (distance < nearest && dx <= area.getWidth() * .3f) {
                hit = { i, j };
                nearest = distance;
            }
        };
        if (shape.empty()) {
            point(area.getCentre().withX(area.getX()), 0);
            point(area.getCentre().withX(area.getRight()), 1);
        }
        for (int j = 0; j < (int) shape.points.size(); ++j) {
            const auto& knot = shape.points[j];
            const auto a = position(shape, area, knot);
            if (knot.time >= shape.start && knot.time <= shape.end) {
                point(a, j);
            }
            if (hit.isHandle() || j + 1 == (int) shape.points.size() || p.x < area.getX() || p.x > area.getRight()) {
                continue;
            }
            const auto b = position(shape, area, shape.points[j + 1]);
            const auto segment = ControlCurve::hitSegment(a, b, knot.bend, p);
            if (segment == ControlCurve::Hit::Grip) {
                const float x = ControlCurve::grip(a, b, knot.bend).x;
                if (x >= area.getX() && x <= area.getRight()) {
                    hit = { i, j, segment };
                }
            } else if (mode == Pitch && hit.index < 0 && segment == ControlCurve::Hit::Curve) {
                hit = { i, j, segment };
            }
        }
        if (hit.index < 0 && contains(shape, area, p)) {
            hit.index = i;
        }
    }
    return hit;
}

void NoteTools::insertPoint() {
    auto& n = editor.sequence.notes[active];
    const auto area = editor.noteBounds(n);
    const float fraction = jlimit(0.f, 1.f, (origin.x - area.getX()) / area.getWidth());
    vertex = n.expression.insert(n.expression.source(fraction));
    const auto& knot = n.expression.points[vertex];
    initialPoint = { knot.time, knot.pitch };
    action = Curve;
}

void NoteTools::editPitch(const MouseEvent& event, PitchHit hit) {
    pointer = origin;
    if (!editor.isNoteSelected(hit.index)) {
        editor.selectNote(hit.index);
    }
    editor.selectedNote = hit.index;
    active = hit.index;
    vertex = hit.vertex;
    auto& n = editor.sequence.notes[active];
    auto& shape = n.expression;
    original = shape;
    if (shape.empty()) {
        shape.range = range;
        shape.points = { { 0.f, 0.f }, { 1.f, 0.f } };
    }
    action = Curve;
    shaped = false;
    removing = event.mods.isRightButtonDown();
    if (removing) {
        if (vertex >= 0 && hit.segment == ControlCurve::Hit::None) {
            if (vertex == 0 || vertex + 1 == (int) shape.points.size()) {
                shape.points[vertex].pitch = 0.f;
            } else {
                shape.points.erase(shape.points.begin() + vertex);
            }
        }
    } else if (hit.segment != ControlCurve::Hit::None) {
        action = Segment;
        const auto area = editor.noteBounds(n);
        const auto a = position(shape, area, shape.points[vertex]);
        const auto b = position(shape, area, shape.points[vertex + 1]);
        segmentSpan = { b.x - a.x, b.y - a.y };
    } else if (vertex >= 0) {
        const auto& knot = shape.points[vertex];
        initialPoint = { knot.time, knot.pitch };
    } else {
        insertPoint();
    }
    editor.repaint();
}

void NoteTools::shapePitch(Point p, bool snap) {
    pointer = p;
    auto& n = editor.sequence.notes[active];
    auto& shape = n.expression;
    auto& knot = shape.points[vertex];
    const auto delta = p - origin;
    if (action == Segment) {
        shaped = ControlCurve::dragSegment(knot.bend, original.points[vertex].bend, segmentSpan, delta, shaped);
        return;
    }
    const auto area = editor.noteBounds(n);
    if (vertex > 0 && vertex + 1 < (int) shape.points.size()) {
        const auto left = shape.points[vertex - 1].time;
        const auto right = shape.points[vertex + 1].time;
        knot.time = jlimit(jmax(shape.start, std::nextafter(left, right)),
                jmin(shape.end, std::nextafter(right, left)),
                initialPoint.x + delta.x * (shape.end - shape.start) / area.getWidth());
    }
    const float value = initialPoint.y - delta.y / area.getHeight();
    knot.pitch = jlimit(-(float) shape.range, (float) shape.range, snap && delta.y != 0.f ? std::round(value) : value);
}

bool NoteTools::wheel(const MouseEvent& event, const MouseWheelDetails& wheel) {
    if (expressionMode() && !editor.automationOnly && lane.wheel(event, wheel)) {
        return true;
    }
    if (mode == Brush || editor.automationOnly || !ControlCurve::sharpnessWheel(event, wheel)) {
        return false;
    }
    const bool dragging = action == Segment;
    if (!dragging) {
        if (action != Idle || event.mods.isRightButtonDown()) {
            return false;
        }
        const auto hit = pitchHit(event.position);
        if (hit.segment != ControlCurve::Hit::Grip) {
            return false;
        }
        origin = event.position;
        editPitch(event, hit);
    }
    shaped = true;
    auto& bend = editor.sequence.notes[active].expression.points[vertex].bend;
    bend = ControlCurve::scrollBend(bend, wheel.deltaY);
    editor.repaint();
    if (!dragging) {
        release();
    }
    return true;
}

}
