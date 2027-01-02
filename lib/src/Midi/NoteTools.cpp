#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

using namespace juce;

int NoteTools::height() const {
    return editor.getHeight() >= 240 && editor.getWidth() >= 550 && !editor.automationOnly ? 34 : 0;
}

void NoteTools::restore(const NoteTools& prior) {
    mode = prior.mode;
    pitchDetail = prior.pitchDetail;
    range = prior.range;
    radius = prior.radius;
    factor = prior.factor;
    lane.restoreView(prior.lane);
}

void NoteTools::choose(Mode next) {
    preview.reset();
    const bool changeLayout = (next == Expression) != expressionMode();
    const bool restoreZoom = pitchMode() && next != Pitch && pitchDetail > 0.;
    mode = next;
    if (restoreZoom) {
        pitchDetail = 0.;
        editor.updatePitchRange();
        editor.viewChanged();
    }
    if (changeLayout) {
        lane.reset(true);
        lane.focus();
        editor.clearControlGesture();
        editor.selectedControl = editor.hoveredControl = -1;
        if (expressionMode() && editor.selectedNotes.empty() && !editor.sequence.notes.empty()) {
            editor.selectNote(0);
        }
        editor.resized();
    }
    pointer.reset();
    editor.hoveredEvent.clear();
    editor.setTooltip({});
    editor.repaint();
}

bool NoteTools::key(const KeyPress& key) {
    if (editor.automationOnly) {
        return false;
    }
    if (action != Idle) {
        if (key == KeyPress::escapeKey) {
            cancel();
        }
        return true;
    }
    if (expressionMode() && lane.key(key)) {
        return true;
    }
    if (key == KeyPress::escapeKey && mode != Draw) {
        choose(Draw);
        return true;
    }
    if (key.getModifiers().isAnyModifierKeyDown()) {
        return false;
    }
    const int tool = String("DVBRE").indexOfChar(CharacterFunctions::toUpperCase((juce_wchar) key.getKeyCode()));
    if (tool >= 0) {
        choose((Mode) tool);
        return true;
    }
    return false;
}

void NoteTools::hidePreview() {
    if (preview) {
        preview.reset();
        editor.repaint();
    }
}

void NoteTools::previewAt(double seconds) {
    if (expressionMode()) {
        lane.previewPoints();
    } else if (editor.noteClipboard && !editor.noteClipboard->notes.empty()) {
        preview = seconds;
        editor.repaint();
    }
}

bool NoteTools::hover(Point point) {
    const auto grid = editor.noteGrid();
    const bool wasToolbar = pointer && pointer->y < height();
    const auto invalidate = [&](Point p) -> PitchHit {
        if (!grid.contains(p)) {
            return {};
        }
        if (mode == Brush) {
            editor.repaint(Area(radius * 2.f, radius * 2.f).withCentre(p).expanded(2.f).getSmallestIntegerContainer());
            return {};
        }
        const auto hit = pitchHit(p);
        if (hit.index >= 0) {
            const auto& n = editor.sequence.notes[hit.index];
            editor.repaint(extent(n.expression, editor.noteBounds(n)).expanded(9.f).getSmallestIntegerContainer());
        }
        return hit;
    };
    const auto prior = pointer ? invalidate(*pointer) : PitchHit {};
    pointer = editor.getLocalBounds().toFloat().contains(point) ? std::optional<Point>(point) : std::nullopt;
    const auto hit = invalidate(point);
    const bool status = mode == Pitch && (prior.isHandle() || hit.isHandle())
            && (prior.index != hit.index || prior.vertex != hit.vertex || prior.segment != hit.segment);
    if (wasToolbar || point.y < height() || status) {
        editor.repaint(0, 0, editor.getWidth(), height());
    }
    if (wasToolbar) {
        editor.setTooltip({});
    }
    if (point.y >= 0 && point.y < height()) {
        for (const auto& item : toolbar()) {
            if (!item.bounds.contains(point)) {
                continue;
            }
            editor.tipBounds = item.bounds.toNearestInt();
            if (item.needsSelection() && editor.selectedNotes.empty()) {
                editor.setTooltip("Select notes first");
                editor.setMouseCursor(MouseCursor::NormalCursor);
                return true;
            }
            editor.setTooltip(item.tooltip());
            const bool drag = item.action > All && item.action != Phrase;
            editor.setMouseCursor(drag ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor);
            return true;
        }
    }
    if (expressionMode() && lane.hover(point)) {
        return true;
    }
    if (hit.isHandle()) {
        editor.hoverNote(hit.index, point);
        editor.setMouseCursor(MouseCursor::DraggingHandCursor);
        return true;
    }
    if (grid.contains(point)) {
        if (mode == Pitch || mode == Brush) {
            editor.hoverNote(mode == Pitch ? hit.index : editor.noteAt(point), point);
            editor.setMouseCursor(MouseCursor::CrosshairCursor);
            return true;
        }
        if (grip().contains(point)) {
            editor.setMouseCursor(MouseCursor::LeftRightResizeCursor);
            return true;
        }
    }
    return false;
}

void NoteTools::resetGroup() {
    lane.reset(true);
    preview.reset();
    originals.clear();
    scale = length = velocity = 1.f;
}

void NoteTools::beginGroup(Action next, float ratio) {
    if (editor.selectedNotes.empty()) {
        return;
    }
    action = next;
    anchor = editor.sequence.durationSeconds;
    double end = 0.;
    for (int index : editor.selectedNotes) {
        const auto& n = editor.sequence.notes[index];
        originals.try_emplace(index, Original { n.velocity, n.startSeconds, n.durationSeconds });
        anchor = jmin(anchor, n.startSeconds);
        end = jmax(end, n.startSeconds + n.durationSeconds);
    }
    span = end - anchor;
    initial = next == Phrase ? scale : next == Velocity ? velocity : length;
    if (ratio > 0.f) {
        transform(ratio);
    }
}

void NoteTools::transform(float value) {
    if (action == Phrase) {
        const bool fits = std::all_of(originals.begin(), originals.end(), [&](const auto& entry) {
            const auto& note = entry.second;
            return anchor + (note.start - anchor + note.duration * length) * value <= editor.durationLimit() + 1.e-9;
        });
        if (!fits && value > initial) {
            return;
        }
        scale = value;
    } else if (action == Velocity) {
        velocity = value;
    } else {
        length = value;
    }
    for (const auto& [index, note] : originals) {
        auto& n = editor.sequence.notes[index];
        if (action == Velocity) {
            n.velocity = jlimit(1, 127, roundToInt(note.velocity * velocity));
        } else {
            n.startSeconds = scale == 1.f ? note.start : anchor + (note.start - anchor) * scale;
            const double minimum = .0001 * 60. / editor.sequence.tempoBpm;
            n.durationSeconds = jmin(editor.durationLimit() - n.startSeconds,
                    jmax(minimum, note.duration * scale * length));
        }
    }
    changed = value != initial;
    editor.repaint();
}

void NoteTools::stroke(Point point) {
    pointer = point;
    const Line<float> path(last, point);
    const int steps = jmax(1, (int) std::ceil(last.getDistanceFrom(point) / (radius * .25f)));
    for (int i = 0; i < (int) editor.sequence.notes.size(); ++i) {
        auto& note = editor.sequence.notes[i];
        auto area = editor.noteBounds(note);
        if (!extent(note.expression, area).expanded((float) radius).intersects(
                Area(last, point).expanded(1.f))) {
            continue;
        }
        float distance = (float) radius;
        for (int step = 0; step <= steps; ++step) {
            const auto p = path.getPointAlongLineProportionally((float) step / steps);
            const float x = jlimit(area.getX(), area.getRight(), p.x);
            const auto& shape = note.expression;
            const float y = area.getCentreY() - area.getHeight() * shape.pitchAt(
                    shape.source((x - area.getX()) / area.getWidth()));
            distance = jmin(distance, p.getDistanceFrom({ x, y }));
        }
        if (distance < radius) {
            const int base = velocities.try_emplace(i, note.velocity).first->second;
            const float t = distance / radius;
            const float weight = 1.f - t * t * (3.f - 2.f * t);
            const int target = jlimit(1, 127, roundToInt(base * (1.f + weight * (factor * .01f - 1.f))));
            const int value = factor >= 100 ? jmax(target, note.velocity) : jmin(target, note.velocity);
            changed |= note.velocity != value;
            note.velocity = value;
        }
    }
    last = point;
}

bool NoteTools::press(const MouseEvent& event) {
    if (editor.automationOnly) {
        return false;
    }
    hidePreview();
    origin = last = event.position;
    scaleTravel = 0.f;
    const bool right = event.mods.isRightButtonDown();
    if (origin.y < height()) {
        for (const auto& item : toolbar()) {
            if (!item.bounds.contains(origin)) {
                continue;
            }
            if (item.tool >= 0) {
                choose((Mode) item.tool);
            } else if (item.action == All) {
                editor.selectAllNotes();
            } else if (item.action == Radius || item.action == Factor) {
                action = item.action;
                initial = (float) (action == Radius ? radius : factor);
            } else if (item.action == BendRange) {
                range = (int) item.value;
            } else {
                const bool reset = event.getNumberOfClicks() == 2 && item.action != Phrase;
                beginGroup(item.action, reset ? 1.f : item.value);
            }
            editor.repaint();
            break;
        }
        return true;
    }
    if (expressionMode() && lane.press(event)) {
        return true;
    }
    if (!editor.noteGrid().contains(origin)) {
        return false;
    }
    if (mode == Brush) {
        if (!right) {
            action = Paint;
            stroke(origin);
            editor.repaint();
        }
        return true;
    }
    const auto hit = pitchHit(origin);
    if (mode == Pitch || hit.isHandle()) {
        if (hit.index >= 0) {
            editPitch(event, hit);
        }
        return true;
    }
    if (!right && !event.mods.isShiftDown()) {
        if (grip().contains(origin)) {
            beginGroup(Phrase, 0.f);
            return true;
        }
        if ((mode == Select || expressionMode()) && editor.noteAt(origin) < 0) {
            editor.selectNote(-1);
            editor.gestureStart = origin;
            editor.selectionBeforeBox.clear();
            editor.selectionBox = Area(origin, origin);
            editor.repaint();
            return true;
        }
    }
    return false;
}

bool NoteTools::drag(const MouseEvent& event) {
    if (expressionMode() && lane.drag(event)) {
        return true;
    }
    const auto p = event.position;
    if (removing) {
        return true;
    }
    const float dx = p.x - origin.x;
    const int delta = roundToInt(dx + origin.y - p.y);
    switch (action) {
        case Idle:
            return false;
        case Paint:
            stroke(p);
            break;
        case Factor:
            factor = jlimit(1, 200, (int) initial + delta);
            break;
        case Radius:
            radius = jlimit(10, 160, (int) initial + delta);
            break;
        case Curve:
        case Segment:
            shapePitch(p, event.mods.isShiftDown());
            break;
        case Phrase: {
            const float width = editor.xForTime(anchor + span) - editor.xForTime(anchor);
            const float ratio = initial * (1.f + dx / jmax(1.f, width));
            const float value = ratio < .375f ? .25f : ratio < .75f ? .5f : ratio < 1.5f ? 1.f : ratio < 3.f ? 2.f : 4.f;
            transform(value);
            break;
        }
        default:
            scaleTravel += (p.x - last.x + last.y - p.y) * (event.mods.isShiftDown() ? .1f : 1.f);
            last = p;
            transform(jlimit(.01f, 2.f, initial + scaleTravel * .01f));
            break;
    }
    editor.repaint();
    return true;
}

void NoteTools::cancel() {
    if (active >= 0) {
        auto& note = editor.sequence.notes[active];
        static_cast<NoteCurve&>(note.expression) = original;
        note.durationSeconds = originalDuration;
        active = -1;
    }
    for (const auto& [i, v] : velocities) {
        editor.sequence.notes[i].velocity = v;
    }
    if (action == Phrase || action == Velocity || action == Length) {
        transform(initial);
    } else if (action == Radius) {
        radius = (int) initial;
    } else if (action == Factor) {
        factor = (int) initial;
    }
    changed = false;
    release();
}

bool NoteTools::release() {
    if (expressionMode() && lane.release()) {
        return true;
    }
    if (action == Idle) {
        return false;
    }
    if (active >= 0) {
        if (action == Segment && splitOnClick && !shaped) {
            insertPoint();
        }
        NoteCurve& shape = editor.sequence.notes[active].expression;
        if (shape.points.size() == 2 && shape.points.front().pitch == 0.f && shape.points.back().pitch == 0.f) {
            shape.points.clear();
            shape.range = original.range;
        }
        const bool resized = originalDuration != editor.sequence.notes[active].durationSeconds;
        if (resized) {
            resetGroup();
        }
        changed = resized || !(original == shape);
    }
    if (action == Paint && changed) {
        resetGroup();
    }
    removing = false;
    const bool commit = changed;
    changed = false;
    velocities.clear();
    active = -1;
    action = Idle;
    editor.repaint();
    if (commit) {
        editor.publish(true);
    }
    return true;
}

}
