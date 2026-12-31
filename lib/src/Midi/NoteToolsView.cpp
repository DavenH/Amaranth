#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"

namespace Amaranth {

using namespace juce;

namespace {

constexpr const char* labels[] { "Draw", "Select", "Bend", "Slide", "Brush" };
constexpr const char* keys[] { "D", "V", "B", "S", "R" };

const Path& icon(int tool) {
    static const Path paths[] {
        Drawable::parseSVGPath("M2 18 L3 13 L14 2 Q15 1 16 2 L18 4 Q19 5 18 6 L7 17 Z M12 4 L16 8 M3 13 L7 17"),
        Drawable::parseSVGPath("M3 2 L17 10 L11 11 L8 17 Z M11 11 L16 18"),
        Drawable::parseSVGPath("M3 15 C10 15 9 5 17 5 M4 15 A1.5 1.5 0 1 1 1 15 A1.5 1.5 0 1 1 4 15 "
                "M19 5 A1.5 1.5 0 1 1 16 5 A1.5 1.5 0 1 1 19 5"),
        Drawable::parseSVGPath("M2 13 H6 C10 13 9 3 14 3 H18 V7 H14 C10 7 11 17 6 17 H2 Z"),
        Drawable::parseSVGPath("M7 11 L15 2 Q19 0 18 5 L10 13 Z M7 11 Q4 10 3.5 14 Q3 17 1.5 17 Q10 19 10 13")
    };
    return paths[tool];
}

}

std::vector<NoteTools::Item> NoteTools::toolbar() const {
    std::vector<Item> items;
    const float width = (float) editor.getWidth();
    const float size = width >= 920 ? 90.f : width >= 760 ? 70.f : 32.f;
    Area row(6.f, 3.f, width - 12.f, 28.f);
    for (int i = Draw; i <= Brush; ++i) {
        items.push_back({ row.removeFromLeft(size).reduced(1.f, 0.f), labels[i], i });
    }
    if (mode == Brush) {
        items.push_back({ row.removeFromRight(120.f), "Radius  " + String(radius) + " px", -1, Radius });
        items.push_back({ row.removeFromRight(120.f), "Factor  " + String(factor) + "%", -1, Factor });
    } else if (mode == Bend || mode == Slide) {
        items.push_back({ row.removeFromRight(135.f), "New notes  +/-" + String(range) + " st" });
    } else {
        const char* ratios[] { "1/4", "1/2", "1", "2", "4" };
        for (int i = 4; i >= 0; --i) {
            items.push_back({ row.removeFromRight(30.f).reduced(1.f, 0.f), ratios[i], -1, Phrase, .25f * (1 << i) });
        }
        row.removeFromRight(6.f);
        items.push_back({ row.removeFromRight(100.f), "Length  " + String(roundToInt(length * 100)) + "%", -1, Length });
        items.push_back({ row.removeFromRight(106.f), "Velocity  " + String(roundToInt(velocity * 100)) + "%", -1, Velocity });
    }
    if (row.getWidth() >= 84.f && mode <= Select) {
        items.push_back({ row.removeFromLeft(80.f), "Select all", -1, All });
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

void NoteTools::paintToolbar(Graphics& g) const {
    const auto& palette = editor.palette;
    g.setFont(FontOptions(12.f));
    if (!height()) {
        g.setColour(palette.patternAutomation);
        g.drawText(labels[mode], 0, 0, PianoRollGrid::keyboardWidth, 24, Justification::centred);
        return;
    }
    g.setColour(palette.raisedSurface);
    g.fillRect(0, 0, editor.getWidth(), height());
    for (const auto& item : toolbar()) {
        const bool enabled = item.tool >= 0 || item.action == All || mode >= Bend || !editor.selectedNotes.empty();
        const bool active = item.tool == mode || (enabled && item.action == Phrase && scale == item.ratio);
        auto bounds = item.bounds;
        const bool hovered = enabled && pointer && bounds.contains(*pointer);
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
    const float fraction = (p.x - area.getX()) / area.getWidth();
    return area.translated(0.f, -area.getHeight() * shape.slideAt(shape.source(fraction))).contains(p);
}

NoteTools::Area NoteTools::extent(const NoteExpression& shape, Area area) {
    return area.getUnion(area.translated(0.f, -area.getHeight() * shape.slide));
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

void NoteTools::paintExpression(Graphics& g, int index) const {
    const auto& n = editor.sequence.notes[index];
    const auto& shape = n.expression;
    const auto area = editor.noteBounds(n);
    const auto& palette = editor.palette;
    const auto at = [&](float fraction, bool bend) {
        const float t = shape.source(fraction);
        return area.getRelativePoint(fraction, .5f - (bend ? shape.pitchAt(t) : shape.slideAt(t)));
    };
    if (area.getRight() < editor.noteGrid().getX() || area.getX() > editor.noteGrid().getRight()) {
        return;
    }
    const int steps = jlimit(12, 256, roundToInt(area.getWidth() / 2.f));
    if (shape.slide) {
        Path ribbon;
        const float half = (area.getHeight() - 1.f) * .5f;
        ribbon.startNewSubPath(at(0.f, false).translated(0.f, -half));
        for (int i = 1; i <= steps; ++i) {
            ribbon.lineTo(at((float) i / steps, false).translated(0.f, -half));
        }
        for (int i = steps; i >= 0; --i) {
            ribbon.lineTo(at((float) i / steps, false).translated(0.f, half));
        }
        ribbon.closeSubPath();
        g.setColour(editor.noteTint(n.pitch));
        g.fillPath(ribbon);
        g.setColour(editor.isNoteSelected(index) ? palette.grid : palette.canvasBackground);
        g.strokePath(ribbon, PathStrokeType(1.f));
        if (mode == Slide) {
            g.setColour(palette.canvasBackground);
            g.fillEllipse(Area(6.f, 6.f).withCentre(at(jlimit(0.f, 1.f, shape.local(shape.slideStart)), false)));
        }
    }
    if (shape.bends.empty() && mode != Bend) {
        return;
    }
    Path path;
    path.startNewSubPath(at(0.f, true));
    for (int i = 1; i <= steps; ++i) {
        path.lineTo(at((float) i / steps, true));
    }
    g.setColour(palette.canvasBackground);
    g.strokePath(path, PathStrokeType(3.f));
    g.setColour(palette.text);
    g.strokePath(path, PathStrokeType(1.4f));
    for (const auto point : shape.bends) {
        const float t = shape.local(point.x);
        if (t >= 0.f && t <= 1.f) {
            const auto dot = Area(7.f, 7.f).withCentre(at(t, true));
            g.setColour(palette.patternAutomation);
            g.fillEllipse(dot);
            g.setColour(palette.canvasBackground);
            g.drawEllipse(dot, 1.2f);
        }
    }
}

void NoteTools::paint(Graphics& g) const {
    if (editor.automationOnly) {
        return;
    }
    paintToolbar(g);
    Graphics::ScopedSaveState save(g);
    const auto grid = editor.noteGrid();
    g.reduceClipRegion(grid.toNearestInt());
    for (int i = 0; i < (int) editor.sequence.notes.size(); ++i) {
        const auto& n = editor.sequence.notes[i];
        if (mode == Bend || !n.expression.empty()) {
            paintExpression(g, i);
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
