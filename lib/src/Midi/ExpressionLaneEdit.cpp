#include "Midi/ExpressionLane.h"
#include "Midi/PresetMidiEditor.h"
#include "Midi/VoiceModulation.h"

namespace Amaranth {

using namespace juce;

void ExpressionLane::reset(bool selectionChanged) {
    if (selectionChanged) {
        linked = false;
    }
    marks.clear();
    hovered = {};
    preview = false;
}

NoteCurve& ExpressionLane::ensure(int index) {
    auto& lane = shape(index).modulation[target];
    if (lane.empty()) {
        lane.points = { { 0, 0 }, { .5f, 0 }, { 1, 0 } };
    }
    return lane;
}

void ExpressionLane::add(int id) {
    if (primary() < 0) {
        return;
    }
    select(primary(), id);
    bool added = false;
    for (int note : destinations()) {
        if (!curve({ note, id })) {
            ensure(note);
            added = true;
        }
    }
    if (added) {
        editor.publish(true);
    }
}

ExpressionLane::Hit ExpressionLane::hit(Point p) const {
    const auto visible = traces();
    for (auto it = visible.rbegin(); it != visible.rend(); ++it) {
        const auto trace = *it;
        const int note = trace.note;
        const auto bounds = span(note);
        if (!bounds.expanded(8.f, 9.f).contains(p)) {
            continue;
        }
        const bool active = primary() == note && trace.id == current();
        const auto& points = curve(trace)->points;
        Hit found;
        float nearest = 10.f;
        for (int i = 0; i < (int) points.size(); ++i) {
            const auto a = position(note, points[i]);
            if (points[i].time >= shape(note).start && points[i].time <= shape(note).end) {
                const float distance = a.getDistanceFrom(p);
                if (distance <= 8.f && distance <= nearest) {
                    nearest = distance;
                    found = { trace, i };
                }
            }
            if (i + 1 == (int) points.size() || !bounds.expanded(0, 8).contains(p)) {
                continue;
            }
            const auto b = position(note, points[i + 1]);
            if (p.x < a.x || p.x > b.x) {
                continue;
            }
            const auto part = ControlCurve::hitSegment(a, b, points[i].bend, p);
            if (active && part == ControlCurve::Hit::Grip) {
                const auto grip = ControlCurve::grip(a, b, points[i].bend);
                const float distance = grip.getDistanceFrom(p);
                if (bounds.expanded(.5f).contains(grip) && distance < nearest) {
                    nearest = distance;
                    found = { trace, i, true };
                }
            }
            if (found.point < 0 && (part != ControlCurve::Hit::None || (a.y == b.y && std::abs(a.y - p.y) < 5))) {
                found = { trace };
            }
        }
        if (found.trace.note >= 0) {
            return found;
        }
    }
    return {};
}

bool ExpressionLane::hover(Point p) {
    if (action != Idle) {
        return true;
    }
    const auto strip = bar();
    const bool onStrip = strip.contains(p);
    const bool overCurves = p.y >= strip.getBottom() && focusedController() < 0;
    const bool inside = onStrip || overCurves;
    if (inside || pointer.y >= strip.getY()) {
        const bool redrawCurves = overCurves || hovered.trace.note >= 0;
        pointer = inside ? p : Point(-1.f, -1.f);
        hovered = overCurves ? hit(p) : Hit{};
        const int y = (int) strip.getY();
        editor.repaint(0, y, editor.getWidth(), redrawCurves ? editor.getHeight() - y : (int) strip.getHeight());
    }
    String tip;
    if (onStrip) {
        for (const auto& tab : tabs()) {
            if ((tab.id == Expand || tab.id == More) && tab.bounds.contains(p)) {
                editor.toolbarTip = tab.bounds.toNearestInt();
                tip = tab.label;
                break;
            }
        }
    }
    if (editor.getTooltip() != tip) {
        editor.setTooltip(tip);
    }
    if (inside) {
        const auto cursor = !expanded && divider().contains(p) ? MouseCursor::UpDownResizeCursor
                : onStrip ? MouseCursor::PointingHandCursor
                : hovered.point >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor;
        editor.setMouseCursor(cursor);
    }
    return inside;
}

bool ExpressionLane::press(const MouseEvent& event) {
    origin = pointer = last = event.position;
    travel = {};
    pendingToggle = -1;
    ownsKeys = origin.y >= bar().getY();
    changed = preview = false;
    if (origin.y < bar().getY()) {
        select(primary(), current());
        if (event.mods.isAltDown() && editor.noteGrid().contains(origin)) {
            editor.selectNote(editor.noteAt(origin));
            editor.repaint();
            return true;
        }
        return false;
    }
    if (bar().contains(origin)) {
        if (divider().contains(origin)) {
            if (expanded) {
                return true;
            }
            if (event.getNumberOfClicks() == 2) {
                fraction = defaultFraction;
                editor.resized();
            } else {
                action = Resize;
                initial = fraction;
                initialHeight = editor.noteGrid().getHeight();
            }
            editor.repaint();
            return true;
        }
        for (const auto& tab : tabs()) {
            if (tab.bounds.contains(origin)) {
                if (tab.id == Expand) {
                    expanded = !expanded;
                    editor.setTooltip({});
                    editor.resized();
                } else if (tab.id == Track && !event.mods.isPopupMenu() && !tab.arrow().contains(origin)) {
                    trackActive = !trackActive;
                    reset();
                    editor.clearControlGesture();
                    editor.selectedControl = editor.hoveredControl = -1;
                    editor.resized();
                } else if (tab.id == Link) {
                    linked = !linked;
                } else if (tab.id > 0) {
                    select(primary(), tab.id);
                } else if (tab.id == Visibility || tab.id == Track || primary() >= 0 || focusedController() >= 0) {
                    menu(tab);
                }
                editor.repaint();
                break;
            }
        }
        return true;
    }
    if (focusedController() >= 0) {
        return false;
    }
    hovered = hit(origin);
    const auto found = hovered;
    if (found.trace.note >= 0 && (found.trace.note != primary() || found.trace.id != current())) {
        select(found.trace.note, found.trace.id);
        return true;
    }
    target = current();
    if (target < 0) {
        return true;
    }
    const bool shift = event.mods.isShiftDown();
    const bool right = event.mods.isRightButtonDown();
    if (found.trace.note < 0 && (event.getNumberOfClicks() < 2 || !span(primary()).contains(origin))) {
        previous = shift ? marks : std::set<int>{};
        marks = previous;
        action = Box;
    } else if (found.grip) {
        capture();
        segment = found.point;
        action = Bend;
        if (right) {
            ensure(primary()).points[segment].bend = {};
            changed = true;
            linkChanges();
        }
    } else if (found.point >= 0) {
        if (!marks.count(found.point)) {
            if (!shift) {
                marks.clear();
            }
            marks.insert(found.point);
        } else if (shift && !right) {
            pendingToggle = found.point;
        }
        if (right) {
            erasePoints();
        } else if (!marks.empty()) {
            capture();
            action = Move;
        }
    } else if (!right) {
        capture();
        const auto bounds = span(primary());
        auto& lane = ensure(primary());
        const float t = shape(primary()).source(jlimit(0.f, 1.f, (origin.x - bounds.getX()) / bounds.getWidth()));
        const int index = lane.insert(t);
        if (found.trace.note < 0) {
            lane.points[index].pitch = (bounds.getCentreY() - origin.y) * 2 / bounds.getHeight();
        }
        marks = { index };
        hovered = { { primary(), target }, index };
        inserted = lane;
        action = Move;
        changed = true;
        linkChanges();
    }
    editor.repaint();
    return true;
}

void ExpressionLane::capture() {
    originals.clear();
    for (int note : destinations()) {
        const auto* lane = curve({ note, target });
        originals[note] = lane ? *lane : NoteCurve{};
    }
}

void ExpressionLane::restore() {
    for (const auto& [note, original] : originals) {
        if (original.empty()) {
            shape(note).modulation.erase(target);
        } else {
            shape(note).modulation[target] = original;
        }
    }
}

void ExpressionLane::nudge(int horizontal, int vertical, bool fine) {
    target = current();
    const auto& source = shape(primary());
    const float step = fine ? .001f : .01f;
    capture();
    movePoints(horizontal * step * (source.end - source.start),
            vertical * (target < VoiceModulation::firstUtility ? 2.f / 127.f : step));
    const bool edited = !(originals.at(primary()) == ensure(primary()));
    if (edited) {
        linkChanges();
        const int index = marks.count(hovered.point) && !hovered.grip ? hovered.point : *marks.begin();
        hovered = { { primary(), target }, index };
        pointer = position(primary(), ensure(primary()).points[index]);
    }
    originals.clear();
    if (edited) {
        editor.publish(true);
    }
}

void ExpressionLane::movePoints(float dt, float dy) {
    const auto& source = shape(primary());
    const auto& before = inserted ? inserted->points : originals.at(primary()).points;
    for (int i : marks) {
        const auto& knot = before[i];
        if (i > 0 && i + 1 < (int) before.size()) {
            if (!marks.count(i - 1) || i == 1) {
                const float gap = jmin(.003f, (knot.time - before[i - 1].time) * .5f);
                const auto min = jmax(source.start, before[i - 1].time + gap);
                dt = jmax(dt, min - knot.time);
            }
            if (!marks.count(i + 1) || i + 2 == (int) before.size()) {
                const float gap = jmin(.003f, (before[i + 1].time - knot.time) * .5f);
                const auto max = jmin(source.end, before[i + 1].time - gap);
                dt = jmin(dt, max - knot.time);
            }
        }
        dy = jlimit(-1.f - knot.pitch, 1.f - knot.pitch, dy);
    }
    auto& points = ensure(primary()).points;
    for (int i : marks) {
        points[i].pitch = jlimit(-1.f, 1.f, before[i].pitch + dy);
        if (i > 0 && i + 1 < (int) before.size()) {
            points[i].time = before[i].time + dt;
        }
    }
}

bool ExpressionLane::drag(const MouseEvent& event) {
    if (action == Idle) {
        return false;
    }
    pointer = event.position;
    travel += (pointer - last) * (event.mods.isShiftDown() ? .1f : 1.f);
    last = pointer;
    if (pointer != origin) {
        pendingToggle = -1;
    }
    if (action == Resize) {
        const float available = jmax(1.f, editor.getHeight() - editor.noteGrid().getY());
        fraction = jlimit(.2f, .8f, (initialHeight + travel.y) / available);
        editor.resized();
    } else if (action == Box) {
        marks = previous;
        const auto& points = ensure(primary()).points;
        for (int i = 0; i < (int) points.size(); ++i) {
            if (Area(origin, pointer).contains(position(primary(), points[i]))
                    && points[i].time >= shape(primary()).start && points[i].time <= shape(primary()).end) {
                marks.insert(i);
            }
        }
    } else {
        const auto& before = originals.at(primary());
        if (action == Move) {
            const auto bounds = span(primary());
            const auto& window = shape(primary());
            movePoints(travel.x * (window.end - window.start) / bounds.getWidth(), -travel.y * 2 / bounds.getHeight());
        } else {
            const auto& knot = before.points[segment];
            const auto size = position(primary(), before.points[segment + 1]) - position(primary(), knot);
            ControlCurve::dragSegment(ensure(primary()).points[segment].bend, knot.bend,
                    { size.x, size.y }, travel, changed);
        }
        changed = !(before == ensure(primary()));
        linkChanges();
    }
    editor.repaint();
    return true;
}

bool ExpressionLane::release() {
    if (action == Idle) {
        return false;
    }
    if (pendingToggle >= 0) {
        marks.erase(pendingToggle);
        pendingToggle = -1;
    }
    if (action == Move || action == Bend) {
        hovered = hit(pointer);
    }
    action = Idle;
    inserted.reset();
    originals.clear();
    editor.repaint();
    if (changed) {
        changed = false;
        editor.publish(true);
    }
    return true;
}

bool ExpressionLane::wheel(const MouseEvent& event, const MouseWheelDetails& wheel) {
    if (event.position.y < bar().getY() || focusedController() >= 0) {
        return false;
    }
    const auto found = hit(event.position);
    if (found.grip && ControlCurve::sharpnessWheel(event, wheel)
            && (action == Idle || (action == Bend && segment == found.point))) {
        target = current();
        if (action == Idle) {
            capture();
        }
        auto& bend = ensure(primary()).points[found.point].bend;
        bend = ControlCurve::scrollBend(bend, wheel.deltaY);
        linkChanges();
        if (action == Idle) {
            originals.clear();
            editor.publish(true);
        } else {
            changed = true;
        }
        editor.repaint();
        return true;
    }
    return false;
}

void ExpressionLane::erasePoints() {
    capture();
    auto& points = ensure(primary()).points;
    for (auto it = marks.rbegin(); it != marks.rend(); ++it) {
        if (*it == 0 || *it + 1 == (int) points.size()) {
            points[*it].pitch = 0;
        } else {
            points.erase(points.begin() + *it);
        }
    }
    linkChanges();
    originals.clear();
    reset();
    editor.publish(true);
}

// Match on normalized note time, never on the ordinal of a knot. A linked
// voice can have different breakpoints, duration, trim and starting level.
void ExpressionLane::linkChanges() {
    if (originals.size() < 2) {
        return;
    }
    const auto& window = shape(primary());
    const auto& before = originals.at(primary());
    const auto& after = ensure(primary());
    for (const auto& [note, original] : originals) {
        if (note == primary()) {
            continue;
        }
        if (before == after) {
            if (original.empty()) {
                shape(note).modulation.erase(target);
            } else {
                ensure(note) = original;
            }
            continue;
        }
        auto& output = ensure(note);
        if (original.empty()) {
            if (window.start == 0 && window.end == 1 && shape(note).start == 0 && shape(note).end == 1) {
                output = after;
            } else {
                replaceSpan(output, visible(after, window).points, shape(note));
            }
            continue;
        }
        output = original;
        auto& points = output.points;
        const auto& destination = shape(note);
        const auto map = [&](float time) { return destination.source(window.local(time)); };
        if (before.points.size() != after.points.size()) {
            const auto missing = [](const NoteCurve& lane, float t) {
                return std::none_of(lane.points.begin(), lane.points.end(), [t](auto& p) { return p.time == t; });
            };
            for (const auto& p : before.points) {
                if (missing(after, p.time)) {
                    const auto at = map(p.time);
                    points.erase(std::remove_if(points.begin() + 1, points.end() - 1,
                            [at](auto& knot) { return knot.time == at; }), points.end() - 1);
                }
            }
            for (const auto& p : after.points) {
                if (missing(before, p.time)) {
                    const auto at = map(p.time);
                    points[output.insert(at)].pitch = p.pitch;
                }
            }
            continue;
        }
        for (size_t i = 0; i < before.points.size(); ++i) {
            const auto& a = before.points[i];
            const auto& b = after.points[i];
            if (a == b || a.time < window.start || a.time > window.end) {
                continue;
            }
            const int index = output.insert(map(a.time));
            auto& point = points[index];
            point.pitch = jlimit(-1.f, 1.f, point.pitch + (b.pitch - a.pitch));
            if (index > 0 && index + 1 < (int) points.size()) {
                point.time = jlimit(std::nextafter(points[index - 1].time, 1.f),
                        std::nextafter(points[index + 1].time, 0.f), map(b.time));
            }
            if (!(a.bend == b.bend)) {
                point.bend = point.bend.moved(b.bend.elbow - a.bend.elbow)
                        .withSharpness(point.bend.sharpness + b.bend.sharpness - a.bend.sharpness);
            }
        }
    }
}

}
