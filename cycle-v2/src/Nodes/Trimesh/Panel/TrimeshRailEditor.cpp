#include "TrimeshRailEditor.h"

#include <Automation/RailOrdering.h>
#include <Curve/Mesh/VertCube.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/PanelRenderer.h>

namespace CycleV2 {

namespace Curve = Amaranth::ControlCurve;

const RailBend& TrimeshRailEditor::Segment::bend() const {
    return cube->railBend(axis);
}

float TrimeshRailEditor::Segment::value(float x) const {
    const float t = juce::jlimit(0.f, 1.f, (x - a.x) / (b.x - a.x));
    return juce::jmap((float) bend().phase.value(t), a.y, b.y);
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
        Segment rail { cube, { panel.sx(first.x), panel.sy(first.y) },
                { panel.sx(last.x), panel.sy(last.y) }, axis };
        if (!Curve::hasGrip(rail.a, rail.b) || pointer.x < rail.a.x || pointer.x > rail.b.x) {
            continue;
        }
        const float distance = Curve::hitGrip(rail.a, rail.b, rail.bend().phase, pointer)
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
    if (!target || !Curve::hitGrip(target->a, target->b, target->bend().phase, event.position)) {
        return false;
    }
    captured = true;
    origin = event.position;
    original = target->bend();
    gesture = { original.phase, (target->b - target->a).toDouble() };
    phaseOnly = event.mods.isAltDown();
    reset = Curve::resetGrip(event);
    neighbours.clear();
    for (size_t i = 1; i < pairs.size(); i += 2) {
        const auto& first = pairs[i - 1];
        const auto& last = pairs[i];
        if (!first.parent || first.parent == target->cube || first.parent != last.parent) {
            continue;
        }
        Segment other { first.parent, { panel.sx(first.x), panel.sy(first.y) },
                { panel.sx(last.x), panel.sy(last.y) }, axis };
        if (juce::jmax(other.a.x, target->a.x) < juce::jmin(other.b.x, target->b.x)
                && juce::jmin(other.a.y, other.b.y) < juce::jmax(target->a.y, target->b.y)
                && juce::jmax(other.a.y, other.b.y) > juce::jmin(target->a.y, target->b.y)) {
            neighbours.push_back(other);
        }
    }
    if (reset) {
        apply({});
    }
    return true;
}

bool TrimeshRailEditor::apply(const Amaranth::ControlBend& bend) {
    const RailBend candidate { bend, phaseOnly ? original.amplitude : bend };
    if (target->bend() == candidate) {
        return false;
    }
    const auto proposed = [&](float x) {
        const float t = (x - target->a.x) / (target->b.x - target->a.x);
        return juce::jmap((float) bend.value(t), target->a.y, target->b.y);
    };
    for (const auto& other : neighbours) {
        const float start = juce::jmax(other.a.x, target->a.x);
        const float end = juce::jmin(other.b.x, target->b.x);
        const auto existing = [&](float x) { return other.value(x); };
        const bool above = target->value(start) < existing(start);
        if (!(above ? Curve::ordered(start, end, proposed, existing)
                    : Curve::ordered(start, end, existing, proposed))) {
            return false;
        }
    }
    target->cube->setRailBend(target->axis, candidate);
    return true;
}

bool TrimeshRailEditor::move(const juce::MouseEvent& event) {
    auto candidate = target->bend().phase;
    return !reset && gesture.move(candidate, event.position - origin, event.mods.isShiftDown()) && apply(candidate);
}

bool TrimeshRailEditor::scroll(float delta) {
    return !reset && apply(gesture.scroll(target->bend().phase, delta));
}

bool TrimeshRailEditor::finish(bool cancel) {
    const bool changed = !(target->bend() == original);
    if (changed && cancel) {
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
    const auto centre = Curve::grip(target->a, target->b, target->bend().phase);
    Curve::drawGrip(captured, [&](float diameter, bool foreground) {
        if (foreground) {
            renderer.setCurrentColour(0.88f, 0.93f, 1.f);
        } else {
            renderer.setCurrentColour(0.09f, 0.12f, 0.17f);
        }
        renderer.drawPoint(diameter, { centre.x, centre.y }, false);
    });
}

}
