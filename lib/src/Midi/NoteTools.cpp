#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

using namespace juce;

int NoteTools::height() const {
    return editor.getHeight() >= 240 && editor.getWidth() >= 550 && !editor.automationOnly ? 34 : 0;
}

void NoteTools::choose(Mode next) {
    preview.reset();
    mode = next;
    pointer.reset();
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
    if (key == KeyPress::escapeKey && mode != Draw) {
        choose(Draw);
        return true;
    }
    if (key.getModifiers().isAnyModifierKeyDown()) {
        return false;
    }
    const int tool = String("DVBSR").indexOfChar(CharacterFunctions::toUpperCase((juce_wchar) key.getKeyCode()));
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
    if (editor.noteClipboard && !editor.noteClipboard->notes.empty()) {
        preview = seconds;
        editor.repaint();
    }
}

bool NoteTools::hover(Point point) {
    if (mode == Brush || height() || pointer) {
        const bool wasToolbar = pointer && pointer->y < height();
        pointer = editor.getLocalBounds().toFloat().contains(point) ? std::optional<Point>(point) : std::nullopt;
        if (mode == Brush) {
            editor.repaint();
        } else if (wasToolbar || point.y < height()) {
            editor.repaint(0, 0, editor.getWidth(), height());
        }
    }
    if (point.y >= 0 && point.y < height()) {
        for (const auto& item : toolbar()) {
            if (item.bounds.contains(point)) {
                const bool drag = item.action > All && item.action != Phrase;
                editor.setMouseCursor(drag ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor);
                return true;
            }
        }
    }
    if (editor.noteGrid().contains(point)) {
        if (mode >= Bend || grip().contains(point)) {
            editor.setMouseCursor(mode >= Bend ? MouseCursor::CrosshairCursor : MouseCursor::LeftRightResizeCursor);
            return true;
        }
    }
    return false;
}

void NoteTools::resetGroup() {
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
            const float y = area.getCentreY() - area.getHeight() * shape.slideAt(
                    shape.source((x - area.getX()) / area.getWidth()));
            distance = jmin(distance, p.getDistanceFrom({ x, y }));
        }
        if (distance < radius) {
            const int base = velocities.try_emplace(i, note.velocity).first->second;
            const float weight = 1.f - NoteExpression::smooth(distance / radius);
            const int target = jlimit(1, 127, roundToInt(base * (1.f + weight * (factor * .01f - 1.f))));
            const int value = factor >= 100 ? jmax(target, note.velocity) : jmin(target, note.velocity);
            changed |= note.velocity != value;
            note.velocity = value;
        }
    }
    last = point;
}

bool NoteTools::editPitch(Point p, int index, bool remove) {
    vertex = -1;
    if (mode == Bend) {
        float nearest = 8.f;
        for (int i = 0; i < (int) editor.sequence.notes.size(); ++i) {
            const auto& n = editor.sequence.notes[i];
            const auto& shape = n.expression;
            const auto area = editor.noteBounds(n);
            for (int j = 0; j < (int) shape.bends.size(); ++j) {
                const auto t = shape.bends[j].x;
                if (t < shape.start || t > shape.end) {
                    continue;
                }
                const auto pos = area.getRelativePoint(shape.local(t), .5f - shape.pitchAt(t));
                if (pos.getDistanceFrom(p) < nearest) {
                    nearest = pos.getDistanceFrom(p);
                    vertex = j;
                    index = i;
                }
            }
        }
    }
    if (index < 0) {
        return true;
    }
    editor.selectNote(index);
    auto& n = editor.sequence.notes[index];
    auto& shape = n.expression;
    active = index;
    original = shape;
    if (remove) {
        removing = true;
        if (mode == Slide) {
            shape.slide = 0;
        } else if (vertex >= 0) {
            shape.bends.erase(shape.bends.begin() + vertex);
        } else {
            shape.bends.clear();
        }
        action = mode == Slide ? Glide : Curve;
        changed = !(original == shape);
        editor.repaint();
        return true;
    }
    if (shape.empty()) {
        shape.range = range;
    }
    const auto area = editor.noteBounds(n);
    const float t = shape.source((p.x - area.getX()) / area.getWidth());
    if (mode == Slide) {
        action = Glide;
        initialPoint = { shape.slide ? shape.slideStart : t, (float) shape.slide };
    } else {
        action = Curve;
        if (vertex < 0) {
            auto& points = shape.bends;
            const auto it = std::lower_bound(points.begin(), points.end(), t,
                    [](Point a, float x) { return a.x < x; });
            vertex = (int) (it - points.begin());
            points.insert(it, { jlimit(.001f, .999f, t), 0.f });
        }
        initialPoint = shape.bends[vertex];
    }
    shapePitch(p);
    editor.repaint();
    return true;
}

void NoteTools::shapePitch(Point p) {
    auto& n = editor.sequence.notes[active];
    auto& shape = n.expression;
    const auto area = editor.noteBounds(n);
    const float time = initialPoint.x + (p.x - origin.x) * (shape.end - shape.start) / area.getWidth();
    const float pitch = initialPoint.y + (origin.y - p.y) / area.getHeight();
    if (action == Glide) {
        shape.slideStart = jlimit(.01f, .95f, time);
        shape.slide = jlimit(jmax(-shape.range, -n.pitch), jmin(shape.range, 127 - n.pitch), roundToInt(pitch));
    } else {
        auto& points = shape.bends;
        const auto left = vertex ? points[vertex - 1].x : 0.f;
        const auto right = vertex + 1 < (int) points.size() ? points[vertex + 1].x : 1.f;
        const float low = jmax(shape.start, std::nextafter(left, right));
        const float high = jmin(shape.end, std::nextafter(right, left));
        if (low > high) {
            shape = original;
            active = -1;
            action = Idle;
            return;
        }
        const float t = jlimit(low, high, time);
        const float slide = shape.slideAt(t);
        points[vertex] = { t, jlimit(-shape.range - slide, shape.range - slide, roundToInt(pitch * 10.f) * .1f) };
    }
    changed = !(original == shape);
}

bool NoteTools::press(const MouseEvent& event) {
    if (editor.automationOnly) {
        return false;
    }
    hidePreview();
    origin = last = event.position;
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
            } else if (item.action == Idle) {
                range = range == 2 ? 12 : 2;
            } else {
                beginGroup(item.action, item.ratio);
            }
            editor.repaint();
            break;
        }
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
    const int index = editor.noteAt(origin);
    if (mode == Slide || mode == Bend) {
        return editPitch(origin, index, right);
    }
    if (!right && !event.mods.isShiftDown()) {
        if (grip().contains(origin)) {
            beginGroup(Phrase, 0.f);
            return true;
        }
        if (mode == Select && index < 0) {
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

bool NoteTools::drag(Point p) {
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
        case Glide:
            shapePitch(p);
            break;
        case Phrase: {
            const float width = editor.xForTime(anchor + span) - editor.xForTime(anchor);
            const float ratio = initial * (1.f + dx / jmax(1.f, width));
            const float value = ratio < .375f ? .25f : ratio < .75f ? .5f : ratio < 1.5f ? 1.f : ratio < 3.f ? 2.f : 4.f;
            transform(value);
            break;
        }
        default:
            transform(jlimit(.01f, 2.f, initial + delta * .01f));
            break;
    }
    editor.repaint();
    return true;
}

void NoteTools::cancel() {
    if (active >= 0) {
        editor.sequence.notes[active].expression = original;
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
    if (action == Idle) {
        return false;
    }
    if (active >= 0 && editor.sequence.notes[active].expression.empty()) {
        editor.sequence.notes[active].expression = {};
        changed = !original.empty();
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
