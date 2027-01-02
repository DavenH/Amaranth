#include "TrimeshRailEditor.h"

#include <Automation/RailOrdering.h>
#include <Curve/Mesh/VertCube.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/PanelRenderer.h>

namespace CycleV2 {

namespace Curve = Amaranth::ControlCurve;

TrimeshRailEditor::Segment TrimeshRailEditor::Segment::project(
        Panel& panel, const SimpleIcpt& first, const SimpleIcpt& last, int axis) {
    return { first.parent, { panel.sx(first.x), panel.sy(first.y) }, { panel.sx(last.x), panel.sy(last.y) },
            axis, panel.sy(1.f) - panel.sy(0.f), first.parent->railBend(axis) };
}

float TrimeshRailEditor::Segment::value(float x) const {
    const float t = juce::jlimit(0.f, 1.f, (x - a.x) / (b.x - a.x));
    const float u = (float) shape.phase.value(t);
    return juce::jmap(u, a.y, b.y) + scale * shape.phaseDepth() * (u - t);
}

juce::Point<float> TrimeshRailEditor::Segment::span() const {
    const float lift = scale * (a.y == b.y ? RailBend::lift : shape.phaseDepth());
    return { b.x - a.x, b.y - a.y + lift };
}

juce::Point<float> TrimeshRailEditor::Segment::grip() const {
    const float x = Curve::grip(a, a + span(), shape.phase).x;
    return { x, value(x) };
}

float TrimeshRailEditor::Segment::turningPoint(float start, float end) const {
    if (shape.phaseLift && span().y != 0.f) {
        const auto turn = shape.phase.tangentAtSlope(scale * shape.phaseDepth() / span().y);
        if (turn) {
            return juce::jlimit(start, end, juce::jmap((float) turn->x, a.x, b.x));
        }
    }
    return start;
}

bool TrimeshRailEditor::Segment::separated(const Segment& other, bool above) const {
    const float start = juce::jmax(a.x, other.a.x);
    const float end = juce::jmin(b.x, other.b.x);
    const auto candidate = [&](float x) { return value(x); };
    const auto existing = [&](float x) { return other.value(x); };
    // Split displacement curves at their extrema before applying Reverb's
    // monotone separation test.
    const float first = turningPoint(start, end);
    const float second = other.turningPoint(start, end);
    float left = start;
    for (const float right : { juce::jmin(first, second), juce::jmax(first, second), end }) {
        if (left < right && !(above ? Curve::ordered(left, right, candidate, existing)
                                   : Curve::ordered(left, right, existing, candidate))) {
            return false;
        }
        left = right;
    }
    return true;
}

bool TrimeshRailEditor::hover(Panel& panel, const std::vector<SimpleIcpt>& pairs,
        int axis, juce::Point<float> pointer) {
    if (captured) {
        return false;
    }
    const auto previous = target;
    target.reset();
    float best = 11.f;
    for (size_t i = 1; i < pairs.size(); i += 2) {
        const auto& first = pairs[i - 1];
        const auto& last = pairs[i];
        auto* cube = first.parent;
        if (!cube || cube != last.parent || cube->guideCurveAt(Vertex::Phase) >= 0
                || cube->guideCurveAt(Vertex::Red) >= 0 || cube->guideCurveAt(Vertex::Blue) >= 0) {
            continue;
        }
        const auto rail = Segment::project(panel, first, last, axis);
        if (!Curve::hasGrip(rail.a, rail.a + rail.span()) || pointer.x < rail.a.x || pointer.x > rail.b.x) {
            continue;
        }
        const float distance = Curve::hitGrip(rail.grip(), pointer)
                ? 0.f : std::abs(rail.value(pointer.x) - pointer.y);
        if (distance < best) {
            target = rail;
            best = distance;
        }
    }
    return target.has_value() != previous.has_value()
            || (target && (target->cube != previous->cube || target->a != previous->a));
}

bool TrimeshRailEditor::begin(Panel& panel, const std::vector<SimpleIcpt>& pairs,
        int axis, const juce::MouseEvent& event) {
    hover(panel, pairs, axis, event.position);
    if (!target || !Curve::hitGrip(target->grip(), event.position)) {
        return false;
    }
    captured = true;
    origin = event.position;
    original = target->shape;
    mode = event.mods.isCommandDown() ? Mode::Amplitude : event.mods.isAltDown() ? Mode::Phase : Mode::Linked;
    gesture = { activeBend(), target->span().toDouble() };
    const auto low = target->cube->getFace(axis, VertCube::LowPole);
    const auto high = target->cube->getFace(axis, VertCube::HighPole);
    liftAmplitude = true;
    for (int i = 0; i < 4; ++i) {
        liftAmplitude &= low[i]->values[Vertex::Amp] == high[i]->values[Vertex::Amp];
    }
    reset = Curve::resetGrip(event);
    neighbours.clear();
    for (size_t i = 1; i < pairs.size(); i += 2) {
        const auto& first = pairs[i - 1];
        const auto& last = pairs[i];
        if (!first.parent || first.parent == target->cube || first.parent != last.parent) {
            continue;
        }
        const auto other = Segment::project(panel, first, last, axis);
        const float margin = std::abs(other.scale) * (other.shape.phaseDepth()
                + (target->a.y == target->b.y ? RailBend::lift : original.phaseDepth()));
        if (other.a.x < other.b.x
                && juce::jmax(other.a.x, target->a.x) < juce::jmin(other.b.x, target->b.x)
                && juce::jmin(other.a.y, other.b.y) - margin < juce::jmax(target->a.y, target->b.y)
                && juce::jmax(other.a.y, other.b.y) + margin > juce::jmin(target->a.y, target->b.y)) {
            neighbours.push_back(other);
        }
    }
    if (reset) {
        apply({});
    }
    return true;
}

const Amaranth::ControlBend& TrimeshRailEditor::activeBend() const {
    return mode == Mode::Amplitude ? target->shape.amplitude : target->shape.phase;
}

bool TrimeshRailEditor::apply(const Amaranth::ControlBend& bend) {
    Segment proposed = *target;
    if (mode != Mode::Amplitude) {
        proposed.shape.phase = bend;
        proposed.shape.phaseLift = !bend.straight() && (original.phaseLift || target->a.y == target->b.y);
    }
    if (mode != Mode::Phase) {
        proposed.shape.amplitude = bend;
        proposed.shape.amplitudeLift = !bend.straight() && (original.amplitudeLift || liftAmplitude);
    }
    if (target->shape == proposed.shape) {
        return false;
    }
    if (mode != Mode::Amplitude) {
        for (const auto& other : neighbours) {
            const float start = juce::jmax(other.a.x, target->a.x);
            if (!proposed.separated(other, target->value(start) < other.value(start))) {
                return false;
            }
        }
    }
    target->shape = proposed.shape;
    target->cube->setRailBend(target->axis, target->shape);
    return true;
}

bool TrimeshRailEditor::move(const juce::MouseEvent& event) {
    auto candidate = activeBend();
    return !reset && gesture.move(candidate, event.position - origin, event.mods.isShiftDown()) && apply(candidate);
}

bool TrimeshRailEditor::scroll(float delta) {
    return !reset && apply(gesture.scroll(activeBend(), delta));
}

bool TrimeshRailEditor::finish(bool cancel) {
    if (target->shape.straight() && original.straight()) {
        target->shape = original;
    }
    const bool changed = !(target->shape == original);
    if (changed && cancel) {
        target->shape = original;
        target->cube->setRailBend(target->axis, original);
    }
    captured = false;
    neighbours.clear();
    return changed && !cancel;
}

void TrimeshRailEditor::clear() {
    target.reset();
    captured = false;
    neighbours.clear();
}

void TrimeshRailEditor::draw(PanelRenderer& renderer) const {
    if (!target) {
        return;
    }
    const auto centre = target->grip();
    Curve::drawGrip(captured, [&](float diameter, bool foreground) {
        if (foreground && captured && mode == Mode::Amplitude) {
            renderer.setCurrentColour(1.f, 0.78f, 0.45f);
        } else if (foreground) {
            renderer.setCurrentColour(0.88f, 0.93f, 1.f);
        } else {
            renderer.setCurrentColour(0.09f, 0.12f, 0.17f);
        }
        // CommonGL sizes points in pixels at its 2x reference density.
        renderer.drawPoint(2.f * diameter, { centre.x, centre.y }, false);
    });
}

}
