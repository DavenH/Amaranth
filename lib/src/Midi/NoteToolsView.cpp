#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

using namespace juce;

namespace {

constexpr float toolbarInset = 6.f;
constexpr float bendOptionWidth = 42.f;
constexpr const char* labels[] { "Draw", "Select", "Pitch", "Brush", "Expression" };
constexpr const char* keys[] { "D", "V", "B", "R", "E" };

const Path& icon(int tool) {
    static const Path paths[] {
        Drawable::parseSVGPath("M2 18 L3 13 L14 2 Q15 1 16 2 L18 4 Q19 5 18 6 L7 17 Z M12 4 L16 8 M3 13 L7 17"),
        Drawable::parseSVGPath("M3 2 L17 10 L11 11 L8 17 Z M11 11 L16 18"),
        Drawable::parseSVGPath("M2.5 16.5 C12 16.5 8 3.5 17.5 3.5 "
                "M4 16.5 A1.5 1.5 0 1 1 1 16.5 A1.5 1.5 0 1 1 4 16.5 "
                "M19 3.5 A1.5 1.5 0 1 1 16 3.5 A1.5 1.5 0 1 1 19 3.5 "
                "M2 2 V5.5 C2 8.5 6.5 8.5 6.5 5.5 V2 M4.25 7.75 V11"),
        Drawable::parseSVGPath("M7 11 L15 2 Q19 0 18 5 L10 13 Z M7 11 Q4 10 3.5 14 Q3 17 1.5 17 Q10 19 10 13"),
        Drawable::parseSVGPath("M1 16 C7 16 8 4 14 4 L19 4 M1 10 C8 10 11 16 19 16 M5 10 L5 14 M13 2 L13 6")
    };
    return paths[tool];
}

}

String NoteTools::Item::tooltip() const {
    if (tool >= 0 && bounds.getWidth() < 50.f) {
        return label + "\t" + keys[tool];
    }
    switch (action) {
        case BendRange: return "Range for new bends";
        case Velocity:  return "Double-click resets velocity scale";
        case Length:    return "Keeps note starts fixed";
        case Phrase:    return "Scale from first note";
        default:        return {};
    }
}

std::vector<NoteTools::Item> NoteTools::toolbar(Area* remaining) const {
    std::vector<Item> items;
    const float width = (float) editor.getWidth();
    const float size = width >= 920 ? 90.f : width >= 760 ? 68.f : 32.f;
    Area row(toolbarInset, 3.f, width - 2.f * toolbarInset, 28.f);
    for (int i = Draw; i <= Expression; ++i) {
        items.push_back({ row.removeFromLeft(i == Expression && size > 50 ? 112.f : size).reduced(1.f, 0.f), labels[i], i });
    }
    if (mode == Brush) {
        items.push_back({ row.removeFromRight(120.f), "Radius  " + String(radius) + " px", -1, Radius });
        items.push_back({ row.removeFromRight(120.f), "Factor  " + String(factor) + "%", -1, Factor });
    } else if (mode == Pitch) {
        for (int semitones : { 12, 2 }) {
            const auto label = String::fromUTF8("±") + String(semitones);
            items.push_back({ row.removeFromRight(bendOptionWidth), label, -1, BendRange, (float) semitones });
        }
    } else {
        const char* ratios[] { "1/4", "1/2", "1", "2", "4" };
        for (int i = 4; i >= 0; --i) {
            items.push_back({ row.removeFromRight(30.f).reduced(1.f, 0.f), ratios[i], -1, Phrase, .25f * (1 << i) });
        }
        row.removeFromRight(6.f);
        const auto multiplier = [&](const String& name, float amount) {
            if (editor.selectedNotes.empty()) {
                return name;
            }
            return name + String::fromUTF8("  ×") + String(amount, 3).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
        };
        items.push_back({ row.removeFromRight(100.f), multiplier("Length", length), -1, Length });
        items.push_back({ row.removeFromRight(106.f), multiplier("Velocity", velocity), -1, Velocity });
    }
    if (row.getWidth() >= 84.f && (mode <= Select || mode == Expression)) {
        items.push_back({ row.removeFromLeft(80.f), "Select all", -1, All });
    }
    if (remaining) {
        *remaining = row;
    }
    return items;
}

// Stagger chord stems while keeping the first handle clear of the keyboard.
void NoteTools::updateChords() {
    std::map<double, int> counts;
    voices.clear();
    voices.reserve(editor.sequence.notes.size());
    for (const auto& n : editor.sequence.notes) {
        voices.push_back(counts[n.startSeconds]++);
    }
}

float NoteTools::velocityX(size_t index) const {
    const float x = editor.xForTime(editor.sequence.notes[index].startSeconds);
    const int voice = index < voices.size() ? voices[index] : 0;
    const auto grid = editor.velocityGrid();
    return grid.getX() <= x && x < grid.getRight()
            ? jmin(grid.getRight() - 3.f, x + 4.f + 7.f * voice) : x;
}

void NoteTools::paintPitchStatus(Graphics& g, Area row, PitchHit hit) const {
    const auto& palette = editor.palette;
    const auto selector = row.withX(row.getRight()).withWidth(2.f * bendOptionWidth);
    g.setColour(palette.dockSurface);
    g.fillRoundedRectangle(selector, selector.getHeight() * .5f);
    g.setColour(palette.mutedText.withAlpha(.35f));
    g.drawRoundedRectangle(selector.reduced(.5f), (selector.getHeight() - 1.f) * .5f, 1.f);
    if (!hit.isHandle()) {
        return;
    }
    const auto& shape = editor.sequence.notes[hit.index].expression;
    const bool grip = hit.segment == ControlCurve::Hit::Grip;
    String value;
    if (grip) {
        value = "Sharpness  " + String(roundToInt(100 * shape.points[hit.vertex].bend.sharpness)) + "%";
    } else {
        const float pitch = shape.empty() ? 0.f : shape.points[hit.vertex].pitch;
        const int tenths = roundToInt(pitch * 10.f);
        const auto number = tenths % 10 == 0 ? String(tenths / 10) : String(tenths / 10., 1);
        value = (tenths > 0 ? "+" : "") + number + " semis";
    }
    g.setColour(palette.text);
    g.drawText(value, row.withTrimmedRight(12.f), Justification::centredRight);
}

void NoteTools::paintToolbar(Graphics& g, PitchHit hit) const {
    const auto& palette = editor.palette;
    g.setFont(FontOptions(12.f));
    if (!height()) {
        g.setColour(palette.patternAutomation);
        g.drawText(labels[mode], 0, 0, PianoRollGrid::keyboardWidth, 24, Justification::centred);
        return;
    }
    g.setColour(palette.raisedSurface);
    g.fillRect(0, 0, editor.getWidth(), height());
    Area remaining;
    const auto items = toolbar(&remaining);
    if (mode == Pitch) {
        paintPitchStatus(g, remaining, hit);
    } else if (mode != Brush && remaining.getWidth() >= 128.f) {
        const auto count = (int) editor.selectedNotes.size();
        const String scope = count == 0 ? "Select notes to scale"
                : "Scale " + String(count) + (count == 1 ? " note" : " notes");
        g.setColour(palette.mutedText);
        g.drawText(scope, remaining.withTrimmedRight(6.f), Justification::centredRight);
    }
    for (const auto& item : items) {
        const bool enabled = !item.needsSelection() || !editor.selectedNotes.empty();
        const bool active = item.tool == mode || (item.action == BendRange && item.value == range)
                || (enabled && item.action == Phrase && scale == item.value);
        auto bounds = item.bounds;
        const bool hovered = enabled && pointer && bounds.contains(*pointer);
        if (item.action == BendRange) {
            if (active) {
                const auto thumb = bounds.reduced(2.f);
                g.setColour(palette.patternAutomation);
                g.fillRoundedRectangle(thumb, thumb.getHeight() * .5f);
            }
            g.setColour(active ? palette.canvasBackground : hovered ? palette.patternAutomation : palette.text);
            g.drawText(item.label, bounds, Justification::centred);
            continue;
        }
        if (active || hovered || item.action == Phrase) {
            g.setColour(active ? palette.patternAutomation : hovered ? palette.focus.withAlpha(.26f) : palette.dockSurface);
            g.fillRoundedRectangle(bounds, 4.f);
        }
        const auto ink = active ? palette.canvasBackground : enabled ? palette.text : palette.mutedText;
        g.setColour(ink);
        if (item.tool >= 0) {
            const bool compact = bounds.getWidth() < 50;
            const auto area = bounds.removeFromLeft(compact ? bounds.getWidth() : 26.f);
            const auto transform = AffineTransform::scale(.86f).translated(area.getCentreX() - 8.6f, area.getCentreY() - 8.6f);
            g.strokePath(icon(item.tool), PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded), transform);
            if (compact) {
                continue;
            }
            if (bounds.getWidth() > 54) {
                g.setColour(ink.withAlpha(.75f));
                g.drawText(keys[item.tool], bounds.removeFromRight(20.f), Justification::centred);
                g.setColour(ink);
            }
        }
        if (item.action > All && item.action != Phrase) {
            float amount = item.action == Velocity ? velocity / 2.f : length / 2.f;
            if (item.action == Radius || item.action == Factor) {
                amount = item.action == Radius ? (radius - 10) / 150.f : factor / 200.f;
            }
            auto track = bounds.removeFromBottom(7.f).reduced(10.f, 0.f);
            const float y = track.getCentreY();
            const float x = track.getRelativePoint(amount, .5f).x;
            g.setColour(palette.mutedText.withAlpha(.45f));
            g.drawLine(track.getX(), y, track.getRight(), y, 2.f);
            g.setColour(enabled ? palette.patternAutomation : palette.mutedText);
            g.drawLine(track.getX(), y, x, y, 2.f);
            g.fillEllipse(x - 3.f, y - 3.f, 6.f, 6.f);
            g.setColour(ink);
        }
        g.drawText(item.label, bounds, item.tool < 0 ? Justification::centred : Justification::centredLeft);
    }
}

bool NoteTools::contains(const NoteExpression& shape, Area area, Point p) {
    if (p.x < area.getX() || p.x >= area.getRight()) {
        return false;
    }
    const float fraction = (p.x - area.getX()) / area.getWidth();
    return area.translated(0.f, -area.getHeight() * shape.pitchAt(shape.source(fraction))).contains(p);
}

Range<float> NoteTools::pitchOffsets(const NoteCurve& shape) {
    if (shape.empty()) {
        return {};
    }
    auto low = shape.pitchAt(shape.start);
    auto high = low;
    const auto include = [&](float pitch) {
        low = jmin(low, pitch);
        high = jmax(high, pitch);
    };
    include(shape.pitchAt(shape.end));
    for (const auto& knot : shape.points) {
        if (knot.time > shape.start && knot.time < shape.end) {
            include(knot.pitch);
        }
    }
    return { low, high };
}

NoteTools::Area NoteTools::extent(const NoteExpression& shape, Area area) {
    const auto offsets = pitchOffsets(shape);
    return area.translated(0.f, -area.getHeight() * offsets.getEnd())
            .withHeight(area.getHeight() * (1.f + offsets.getLength()));
}

NoteTools::Area NoteTools::group() const {
    Area bounds;
    if (mode <= Select && editor.selectedNotes.size() > 1) {
        for (int index : editor.selectedNotes) {
            const auto& n = editor.sequence.notes[index];
            bounds = bounds.getUnion(extent(n.expression, editor.noteBounds(n)));
        }
    }
    return bounds;
}

NoteTools::Area NoteTools::grip() const {
    const auto bounds = group();
    const auto grid = editor.noteGrid();
    if (bounds.isEmpty() || !bounds.intersects(grid) || bounds.getRight() > grid.getRight() + 1.f) {
        return {};
    }
    return Area(14.f, 14.f).withCentre({ jmin(bounds.getRight(), grid.getRight() - 7.f),
            jmax(bounds.getY() - 7.f, grid.getY() + 7.f) });
}

Path NoteTools::pitchRibbon(const NoteCurve& shape, Area area) {
    Path ribbon;
    if (shape.empty()) {
        ribbon.addRoundedRectangle(area.reduced(0.f, .5f), 2.f);
        return ribbon;
    }
    const float half = jmax(.5f, (area.getHeight() - 1.f) * .5f);
    Path line;
    for (size_t i = 1; i < shape.points.size(); ++i) {
        const auto& a = shape.points[i - 1];
        const auto& b = shape.points[i];
        if (a.time >= shape.end || b.time <= shape.start) {
            continue;
        }
        const float from = jmax(a.time, shape.start);
        const float to = jmin(b.time, shape.end);
        if (line.isEmpty()) {
            line.startNewSubPath(area.getRelativePoint(shape.local(from), .5f - shape.pitchAt(from)));
        }
        const auto end = area.getRelativePoint(shape.local(to), .5f - shape.pitchAt(to));
        if (from == a.time && to == b.time) {
            ControlCurve::append(line, end, a.bend);
        } else {
            ControlCurve::append(line, end, a.bend.retained((from - a.time) / (b.time - a.time),
                    (to - a.time) / (b.time - a.time)));
        }
    }
    // Translate the same polyline vertically so even steep glides keep a full row.
    ribbon.addPath(line, AffineTransform::translation(0.f, -half));
    std::vector<Point> lower;
    for (Path::Iterator it(line); it.next();) {
        lower.emplace_back(it.x1, it.y1 + half);
    }
    for (auto it = lower.rbegin(); it != lower.rend(); ++it) {
        ribbon.lineTo(*it);
    }
    ribbon.closeSubPath();
    return ribbon;
}

void NoteTools::paintExpression(Graphics& g, const PresetMidiNote& n, Area area, bool selected, bool ghost) const {
    if (!g.clipRegionIntersects(extent(n.expression, area).expanded(1.f).getSmallestIntegerContainer())) {
        return;
    }
    const auto& palette = editor.palette;
    const auto ribbon = pitchRibbon(n.expression, area);
    const bool focus = expressionMode() && editor.selectedNote >= 0 && &editor.sequence.notes[editor.selectedNote] == &n;
    const auto tint = focus ? palette.patternAutomation : editor.noteTint(n.pitch);
    const float alpha = expressionMode() && !focus ? (selected ? .75f : .36f) : ghost ? .38f : selected ? 1.f : .9f;
    g.setColour(tint.withAlpha(alpha));
    g.fillPath(ribbon);
    g.setColour(ghost ? palette.text.withAlpha(.65f) : selected ? palette.grid : palette.canvasBackground);
    g.strokePath(ribbon, PathStrokeType(selected ? 2.f : 1.f, PathStrokeType::curved));
}

void NoteTools::paintPitchControls(Graphics& g, PitchHit hit) const {
    if (hit.index < 0) {
        return;
    }
    const auto& n = editor.sequence.notes[hit.index];
    const auto area = editor.noteBounds(n);
    const auto& shape = n.expression;
    const auto& palette = editor.palette;
    const auto at = [&](int i) {
        return shape.empty() ? area.getRelativePoint((float) i, .5f) : position(shape, area, shape.points[i]);
    };
    const int count = shape.empty() ? 2 : (int) shape.points.size();
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(area.withY(0.f).withHeight((float) editor.getHeight()).expanded(9.f, 0.f).toNearestInt());
    for (int i = 0; i + 1 < count; ++i) {
        const auto a = at(i);
        const auto b = at(i + 1);
        const auto bend = shape.empty() ? ControlBend() : shape.points[i].bend;
        const bool hot = hit.segment != ControlCurve::Hit::None && hit.vertex == i;
        Path path;
        path.startNewSubPath(a);
        ControlCurve::append(path, b, bend);
        g.setColour(palette.canvasBackground);
        g.strokePath(path, PathStrokeType(hot ? 4.f : 2.8f));
        g.setColour(palette.text);
        g.strokePath(path, PathStrokeType(hot ? 2.f : 1.2f));
        if (b.x - a.x >= ControlCurve::gripWidth && a.y != b.y) {
            const auto grip = ControlCurve::grip(a, b, bend);
            if (grip.x >= area.getX() && grip.x <= area.getRight()) {
                editor.paintCurveGrip(g, grip, hot && hit.segment == ControlCurve::Hit::Grip);
            }
        }
    }
    const int hot = hit.segment == ControlCurve::Hit::None ? hit.vertex : -1;
    for (int i = 0; i < count; ++i) {
        const auto p = at(i);
        if (i != hot && p.x >= area.getX() && p.x <= area.getRight()) {
            editor.paintCurvePoint(g, p, false);
        }
    }
    if (hot >= 0) {
        const auto p = at(hot);
        const auto ring = Area(14.f, 14.f).withCentre(p);
        g.setColour(palette.canvasBackground);
        g.fillEllipse(ring.expanded(1.f));
        g.setColour(palette.patternAutomation);
        g.drawEllipse(ring, 2.f);
        editor.paintCurvePoint(g, p, true);
    }
}

void NoteTools::paint(Graphics& g) const {
    if (editor.automationOnly) {
        return;
    }
    PitchHit hit;
    if (active >= 0 && !removing) {
        hit = { active, vertex, action == Segment ? ControlCurve::Hit::Grip : ControlCurve::Hit::None };
    } else if (pointer && mode != Brush) {
        hit = pitchHit(*pointer);
    }
    paintToolbar(g, hit);
    if (expressionMode()) {
        lane.paint(g);
        if (editor.noteGrid().isEmpty()) {
            return;
        }
    }
    Graphics::ScopedSaveState save(g);
    const auto grid = editor.noteGrid();
    g.reduceClipRegion(grid.toNearestInt());
    for (int i = 0; i < (int) editor.sequence.notes.size(); ++i) {
        const auto& n = editor.sequence.notes[i];
        if (!n.expression.empty()) {
            paintExpression(g, n, editor.noteBounds(n), editor.isNoteSelected(i), false);
        }
    }
    if (preview && editor.noteClipboard && !editor.noteClipboard->notes.empty()) {
        const auto& clip = *editor.noteClipboard;
        const auto timing = editor.pasteTiming(clip, *preview);
        if (timing) {
            for (const auto& n : clip.notes) {
                auto area = editor.pitchRow(n.pitch);
                const auto x = editor.xForTime(timing->x + n.startSeconds * timing->y);
                const auto end = editor.xForTime(timing->x + (n.startSeconds + n.durationSeconds) * timing->y);
                area = area.withX(x).withWidth(jmax(3.f, end - x));
                if (!n.expression.empty()) {
                    paintExpression(g, n, area, false, true);
                    continue;
                }
                g.setColour(editor.noteTint(n.pitch).withAlpha(.38f));
                g.fillRoundedRectangle(area, 2.f);
                g.setColour(editor.palette.text.withAlpha(.65f));
                g.drawRoundedRectangle(area, 2.f, 1.f);
            }
        }
    }
    const auto bounds = group();
    const auto accent = editor.palette.patternAutomation;
    if (!bounds.isEmpty()) {
        g.setColour(accent.withAlpha(.06f));
        g.fillRect(bounds);
        g.setColour(accent.withAlpha(.6f));
        g.drawRect(bounds, 1.f);
        const auto handle = grip();
        if (!handle.isEmpty()) {
            g.setColour(accent);
            g.drawLine(bounds.getX(), handle.getCentreY(), handle.getCentreX(), handle.getCentreY(), 2.f);
            g.fillRoundedRectangle(handle, 3.f);
            g.setColour(editor.palette.canvasBackground);
            for (float dx : { -2.f, 2.f }) {
                g.drawVerticalLine(roundToInt(handle.getCentreX() + dx), handle.getY() + 4.f, handle.getBottom() - 4.f);
            }
        }
    }
    paintPitchControls(g, hit);
    if (mode == Brush && pointer && grid.contains(*pointer)) {
        const auto area = Area(radius * 2.f, radius * 2.f).withCentre(*pointer);
        g.setColour(accent.withAlpha(.16f));
        g.fillEllipse(area);
        g.setColour(accent);
        g.drawEllipse(area, 1.5f);
        g.fillEllipse(Area(5.f, 5.f).withCentre(*pointer));
    }
}

}
