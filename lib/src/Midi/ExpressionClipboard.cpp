#include "Midi/ExpressionLane.h"
#include "Midi/PresetMidiEditor.h"
#include "Midi/VoiceModulation.h"

namespace Amaranth {

using namespace juce;

namespace {

struct Clipboard {
    enum Kind { Empty, Expression, Curve, Points } kind = Empty;
    int target = -1;
    NoteExpression expression;
    std::vector<NoteCurve::Knot> points;
};

// Message thread only. Keep data independent of the source editor and project.
Clipboard clipboard;

}

NoteCurve ExpressionLane::visible(NoteCurve lane, const NoteExpression& window) {
    if (lane.empty() || (window.start == 0 && window.end == 1)) {
        return lane;
    }
    const int first = lane.insert(window.start);
    const int last = lane.insert(window.end);
    lane.points.erase(lane.points.begin() + last + 1, lane.points.end());
    lane.points.erase(lane.points.begin(), lane.points.begin() + first);
    for (auto& knot : lane.points) {
        knot.time = window.local(knot.time);
    }
    lane.start = 0;
    lane.end = 1;
    return lane;
}

void ExpressionLane::replaceSpan(NoteCurve& destination, const std::vector<Knot>& points, const NoteExpression& window) {
    const float from = window.source(points.front().time);
    const float to = window.source(points.back().time);
    auto& knots = destination.points;
    auto first = std::find_if(knots.begin(), knots.end(), [from](auto& p) { return p.time >= from; });
    auto last = std::find_if(first, knots.end(), [to](auto& p) { return p.time > to; });
    auto it = knots.erase(first, last);
    for (auto knot : points) {
        knot.time = window.source(knot.time);
        if (it != knots.begin() && std::prev(it)->time == knot.time) {
            *std::prev(it) = knot;
        } else {
            it = std::next(knots.insert(it, knot));
        }
    }
}

void ExpressionLane::previewPoints() {
    preview = clipboard.kind == Clipboard::Points;
}

std::vector<ExpressionLane::Knot> ExpressionLane::projected() const {
    auto points = clipboard.points;
    if (points.empty() || primary() < 0) {
        return {};
    }
    const auto& n = editor.sequence.notes[primary()];
    const auto at = (float) ((editor.cursorSeconds - n.startSeconds) / n.durationSeconds);
    const float first = points.front().time;
    const float left = jlimit(0.f, 1.f - (points.back().time - first), at);
    for (auto& knot : points) {
        knot.time = jlimit(0.f, 1.f, left + (knot.time - first));
    }
    return points;
}

std::optional<size_t> ExpressionLane::pasteRegion() const {
    if (!editor.onPasteControls || clipboard.points.empty()) {
        return {};
    }
    const int cc = focusedController();
    const double cursor = editor.cursorSeconds;
    for (size_t i = 0; i < editor.controlRegions.size(); ++i) {
        const auto& region = editor.controlRegions[i];
        const auto window = region.seconds;
        const bool end = cursor == editor.sequence.durationSeconds && cursor == window.getEnd();
        if (region.controller == cc && !window.isEmpty() && (window.contains(cursor) || end)) {
            return i;
        }
    }
    return {};
}

bool ExpressionLane::canPaste() const {
    return focusedController() >= 0 ? pasteRegion().has_value()
            : primary() >= 0 && clipboard.kind != Clipboard::Empty;
}

void ExpressionLane::trackCommand(Command cmd) {
    if (cmd == Remove) {
        if (editor.onRemoveControls && !editor.boxedControls.empty()) {
            auto selected = std::move(editor.boxedControls);
            editor.boxedControls.clear();
            editor.onRemoveControls(selected);
        }
        return;
    }
    const int cc = focusedController();
    const double cursor = editor.cursorSeconds;
    if (cmd == CopyPoints || cmd == CopyCurve || cmd == Copy) {
        const bool selected = cmd != CopyCurve && !editor.boxedControls.empty();
        const auto window = editor.sequence.durationSeconds;
        std::vector<Knot> points;
        for (int i = 0; i < (int) editor.sequence.controls.size(); ++i) {
            const auto& p = editor.sequence.controls[i];
            if (p.controller == cc && (!selected || editor.boxedControls.count(i))) {
                points.push_back({ (float) (p.timeSeconds / window), p.value / 63.5f - 1, p.bend });
            }
        }
        if (points.empty()) {
            return;
        }
        std::stable_sort(points.begin(), points.end(), [](auto& a, auto& b) { return a.time < b.time; });
        points.erase(std::unique(points.begin(), points.end(),
                [](auto& a, auto& b) { return a.time == b.time; }), points.end());
        if (!selected) {
            if (points.front().time > 0) {
                points.insert(points.begin(), { 0, points.front().pitch });
            }
            if (points.back().time < 1) {
                points.push_back({ 1, points.back().pitch });
            }
        }
        clipboard = { selected ? Clipboard::Points : Clipboard::Curve, cc, {}, std::move(points) };
    } else if (cmd == Paste) {
        const auto index = pasteRegion();
        if (!index) {
            return;
        }
        const auto window = editor.controlRegions[*index].seconds;
        auto points = clipboard.points;
        const double start = window.getStart();
        const double length = window.getLength();
        const double width = points.back().time - points.front().time;
        const double delta = clipboard.kind == Clipboard::Points
                ? jlimit(0., 1. - width, (cursor - start) / length) - points.front().time : 0.;
        std::vector<PresetMidiControl> controls;
        for (const auto& point : points) {
            controls.push_back({ cc, roundToInt((point.pitch + 1) * 63.5f),
                    start + length * (delta + point.time), point.bend, Uuid().toString() });
        }
        editor.clearControlGesture();
        editor.onPasteControls(*index, { controls.front().timeSeconds, controls.back().timeSeconds }, controls);
    }
}

void ExpressionLane::command(Command cmd) {
    if (focusedController() >= 0) {
        trackCommand(cmd);
        return;
    }
    if (primary() < 0) {
        return;
    }
    preview = false;
    target = current();
    const auto& source = shape(primary());
    if (cmd == Copy) {
        clipboard = { Clipboard::Expression, target };
        static_cast<NoteCurve&>(clipboard.expression) = visible(source, source);
        for (const auto& [id, lane] : source.modulation) {
            clipboard.expression.modulation.emplace(id, visible(lane, source));
        }
    } else if (cmd == CopyCurve && target >= 0) {
        clipboard = { Clipboard::Curve, target };
        clipboard.points = visible(ensure(primary()), source).points;
    } else if (cmd == CopyPoints && !marks.empty() && target >= 0) {
        clipboard = { Clipboard::Points, target };
        for (int index : marks) {
            auto knot = ensure(primary()).points[index];
            knot.time = source.local(knot.time);
            clipboard.points.push_back(knot);
        }
        preview = true;
    } else if (cmd == Paste && clipboard.kind != Clipboard::Empty) {
        if (target < 0 || clipboard.kind == Clipboard::Expression) {
            target = clipboard.target;
        }
        if (clipboard.kind != Clipboard::Expression && !VoiceModulation::validTarget(target)) {
            return;
        }
        const auto points = clipboard.kind == Clipboard::Points ? projected() : clipboard.points;
        for (int note : destinations()) {
            if (clipboard.kind == Clipboard::Expression) {
                shape(note) = clipboard.expression;
            } else {
                replaceSpan(ensure(note), points, shape(note));
            }
        }
        reset();
        if (clipboard.kind == Clipboard::Points) {
            const auto& result = ensure(primary()).points;
            const auto from = source.source(points.front().time);
            const auto to = source.source(points.back().time);
            for (int i = 0; i < (int) result.size(); ++i) {
                if (result[i].time >= from && result[i].time <= to) {
                    marks.insert(i);
                }
            }
        }
        editor.publish(true);
    } else if (cmd == Remove && !marks.empty()) {
        erasePoints();
    } else if (cmd == Clear && target >= 0) {
        for (int note : destinations()) {
            shape(note).modulation.erase(target);
        }
        reset();
        editor.publish(true);
    }
    editor.repaint();
}

bool ExpressionLane::key(const KeyPress& key) {
    if (action != Idle) {
        if (key == KeyPress::escapeKey) {
            if (action == Resize) {
                fraction = initial;
                editor.resized();
            } else if (action == Box) {
                marks = previous;
            } else {
                restore();
                if (inserted) {
                    marks.clear();
                }
            }
            pendingToggle = -1;
            changed = false;
            release();
        }
        return true;
    }
    const auto mods = key.getModifiers();
    if (key == KeyPress::escapeKey && (!marks.empty() || preview)) {
        reset();
        editor.repaint();
        return true;
    }
    if (key == KeyPress::deleteKey || key == KeyPress::backspaceKey) {
        if (!marks.empty()) {
            command(Remove);
            return true;
        }
        return ownsKeys && editor.selectedControl < 0;
    }
    if (ownsKeys && editor.selectedControl < 0 && !mods.withoutFlags(ModifierKeys::shiftModifier).isAnyModifierKeyDown()) {
        const int code = key.getKeyCode();
        const int dx = (code == KeyPress::rightKey) - (code == KeyPress::leftKey);
        const int dy = (code == KeyPress::upKey) - (code == KeyPress::downKey);
        if (dx || dy) {
            if (!marks.empty() && current() >= 0) {
                nudge(dx, dy, mods.isShiftDown());
            }
            return true;
        }
    }
    if (mods.isCommandDown() || mods.isCtrlDown()) {
        switch (CharacterFunctions::toUpperCase((juce_wchar) key.getKeyCode())) {
            case 'C':
                command(mods.isShiftDown() ? CopyCurve : marks.empty() ? Copy : CopyPoints);
                return true;
            case 'V':
                command(Paste);
                return true;
            case 'X':
                if (!marks.empty() || !editor.boxedControls.empty()) {
                    command(CopyPoints);
                    command(Remove);
                }
                return true;
        }
    }
    return false;
}

}
