#include "Midi/ExpressionLane.h"
#include "Midi/PresetMidiEditor.h"
#include "Midi/VoiceModulation.h"

namespace Amaranth {

using namespace juce;

Colour ExpressionLane::colour(int id) const {
    constexpr uint32 dark[] { 0xffffcd57, 0xffff8086, 0xff79b4ff, 0xff65dfcb, 0xffce99ff, 0xffa6d779 };
    constexpr uint32 light[] { 0xff985100, 0xffbe3549, 0xff235cb3, 0xff00786c, 0xff833e9c, 0xff456a18 };
    const int index = id >= VoiceModulation::firstUtility ? id - VoiceModulation::firstUtility : id + 2;
    return Colour((editor.palette.text.getBrightness() > .5f ? dark : light)[index % 6]);
}

void ExpressionLane::paintTrace(Graphics& g, Trace trace, bool active) const {
    const auto& points = curve(trace)->points;
    if (points.empty()) {
        return;
    }
    const int note = trace.note;
    const auto bounds = span(note);
    const auto ink = colour(trace.id);
    const bool hot = trace.note == hovered.trace.note && trace.id == hovered.trace.id;
    Graphics::ScopedSaveState save(g);
    if (!g.reduceClipRegion(bounds.expanded(6.f, 10.f).getSmallestIntegerContainer())) {
        return;
    }
    Path line;
    const auto start = position(note, points.front());
    line.startNewSubPath(start);
    for (size_t i = 1; i < points.size(); ++i) {
        ControlCurve::append(line, position(note, points[i]), points[i - 1].bend);
    }
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(bounds.expanded(1.f, 4.f).getSmallestIntegerContainer());
        if (active) {
            auto fill = line;
            const auto baseline = trace.id < VoiceModulation::firstUtility ? bounds.getBottom() : bounds.getCentreY();
            fill.lineTo(line.getCurrentPosition().x, baseline);
            fill.lineTo(start.x, baseline);
            fill.closeSubPath();
            g.setColour(ink.withAlpha(.13f));
            g.fillPath(fill);
            g.setColour(editor.palette.canvasBackground.withAlpha(.65f));
            g.strokePath(line, PathStrokeType(4.f));
        }
        const float secondary = note == primary() ? .72f : .43f;
        const bool compact = bounds.getHeight() < 85.f && view == Focus;
        g.setColour(ink.withAlpha(active || hot ? 1.f : compact ? secondary * .72f : secondary));
        if (note == primary()) {
            g.strokePath(line, PathStrokeType(active || hot ? 2.2f : 1.4f, PathStrokeType::curved));
        } else {
            Path dashes;
            const float pattern[] { 2.5f, 2.f };
            PathStrokeType(hot ? 2.f : 1.25f).createDashedStroke(dashes, line, pattern, 2);
            g.fillPath(dashes);
        }
    }
    if (!active) {
        return;
    }
    for (int i = 0; i < (int) points.size(); ++i) {
        const auto p = position(note, points[i]);
        if (i + 1 < (int) points.size()) {
            const auto end = position(note, points[i + 1]);
            if (p.y != end.y && end.x - p.x >= ControlCurve::gripWidth) {
                const auto handle = ControlCurve::grip(p, end, points[i].bend);
                if (bounds.expanded(.5f).contains(handle)) {
                    const bool over = hovered.grip && hovered.point == i;
                    editor.paintCurveGrip(g, handle, over);
                    g.setColour(ink);
                    g.fillEllipse(Area(7, 7).withCentre(handle));
                    g.setColour(editor.palette.dockSurface);
                    g.fillEllipse(Area(4, 4).withCentre(handle));
                }
            }
        }
        if (points[i].time < shape(note).start || points[i].time > shape(note).end) {
            continue;
        }
        const auto dot = Area(8, 8).withCentre(p);
        g.setColour(editor.palette.dockSurface);
        g.fillEllipse(dot.expanded(1.3f));
        g.setColour(ink);
        g.fillEllipse(dot);
        if (marks.count(i) || (hot && !hovered.grip && hovered.point == i)) {
            g.drawEllipse(dot.expanded(3.f), 1.4f);
        }
    }
}

void ExpressionLane::paintTrack(Graphics& g) const {
    const int cc = trackController();
    if (cc < 0 || view == Compare || view == Isolate) {
        return;
    }
    const auto grid = plot();
    for (const auto& region : editor.controlRegions) {
        if (region.controller != cc) {
            continue;
        }
        const auto vertices = editor.controlVertices(region);
        if (vertices.empty()) {
            continue;
        }
        Graphics::ScopedSaveState clip(g);
        const float left = editor.xForTime(region.seconds.getStart());
        const float right = editor.xForTime(region.seconds.getEnd());
        if (!g.reduceClipRegion(grid.withLeft(left).withRight(right).expanded(0, 2).getSmallestIntegerContainer())) {
            continue;
        }
        const auto at = [&](const PresetMidiControl& point) {
            return Point(editor.xForTime(point.timeSeconds), grid.getBottom() - grid.getHeight() * point.value / 127.f);
        };
        Path line, dashes;
        const auto start = at(*vertices.front().point);
        line.startNewSubPath(jmin(left, start.x), start.y);
        line.lineTo(start);
        for (size_t i = 1; i < vertices.size(); ++i) {
            ControlCurve::append(line, at(*vertices[i].point), vertices[i - 1].point->bend);
        }
        line.lineTo(jmax(line.getCurrentPosition().x, right), line.getCurrentPosition().y);
        const float pattern[] { 4.f, 2.5f };
        PathStrokeType(1.25f).createDashedStroke(dashes, line, pattern, 2);
        g.setColour(colour(1).withAlpha(.54f));
        g.fillPath(dashes);
    }
}

void ExpressionLane::paint(Graphics& g) const {
    const auto& palette = editor.palette;
    const auto strip = bar();
    const auto grid = plot();
    const auto bottom = (float) editor.getHeight();
    const int id = current();
    const bool shared = focusedController() >= 0;
    g.setColour(palette.raisedSurface);
    g.fillRect(strip);
    const auto split = divider();
    if (!expanded) {
        palette.paintDivider(g, split.toNearestInt(), editor.getWidth() / 2, MidiEditorPalette::DividerStyle::Lane,
                action == Resize || split.contains(pointer));
    }
    g.setFont(FontOptions(13.f));
    for (const auto& tab : tabs()) {
        auto box = tab.bounds.reduced(2, 0);
        const bool on = shared ? tab.id == Track : (tab.id > 0 && tab.id == id) || (tab.id == Link && linked);
        const bool hot = tab.bounds.contains(pointer);
        const auto ink = tab.id > 0 ? colour(tab.id) : tab.id == Track ? colour(1) : palette.patternAutomation;
        if (on || hot || tab.id == Visibility) {
            g.setColour(on ? ink.withAlpha(.15f) : hot ? palette.focus.withAlpha(.2f) : palette.dockSurface);
            g.fillRoundedRectangle(box, 3.f);
        }
        if (tab.id == Expand || tab.id == More) {
            const auto p = box.getCentre();
            g.setColour(palette.text);
            if (tab.id == More) {
                for (float dx : { -5.f, 0.f, 5.f }) {
                    g.fillEllipse(Area(3, 3).withCentre(p.translated(dx, 0)));
                }
            } else {
                const float edge = expanded ? 2.f : 7.f;
                const float length = expanded ? 5.f : -5.f;
                for (float x : { -1.f, 1.f }) {
                    for (float y : { -1.f, 1.f }) {
                        const auto corner = p.translated(x * edge, y * edge);
                        g.drawLine(Line<float>(corner, corner.translated(x * length, 0)), 1.5f);
                        g.drawLine(Line<float>(corner, corner.translated(0, y * length)), 1.5f);
                    }
                }
            }
            continue;
        }
        if (tab.id > 0) {
            g.setColour(ink);
            if (on) {
                g.fillRect(box.removeFromBottom(2));
            }
            g.fillEllipse(Area(8, 8).withCentre(box.removeFromLeft(20).getCentre()));
        } else if (tab.id == Track) {
            g.setColour(ink);
            const auto p = box.removeFromLeft(24).getCentre();
            g.drawLine(p.x - 8, p.y, p.x - 2, p.y, 2);
            g.drawLine(p.x + 2, p.y, p.x + 8, p.y, 2);
        } else if (tab.id == Link) {
            const auto icon = Area(12, 12).withCentre(box.removeFromLeft(18).getCentre());
            g.setColour(on ? ink : palette.mutedText);
            g.drawRoundedRectangle(icon, 2, 1);
            if (on) {
                g.fillRoundedRectangle(icon.reduced(2.f), 1.f);
            }
        }
        if (tab.id == Visibility || tab.id == Edit || tab.id == Track || (tab.id == Voice && editor.selectedNotes.size() > 1)) {
            const auto arrow = tab.arrow();
            box.setRight(arrow.getX());
            const auto p = arrow.getCentre();
            g.setColour(palette.text);
            g.drawLine(p.x - 4, p.y - 2, p.x, p.y + 2, 1.3f);
            g.drawLine(p.x, p.y + 2, p.x + 4, p.y - 2, 1.3f);
        }
        g.setColour(tab.id == Voice || on ? ink : palette.text);
        if (tab.id == Add) {
            const auto p = box.getCentre();
            g.drawLine(p.x - 6, p.y, p.x + 6, p.y, 1.5f);
            g.drawLine(p.x, p.y - 6, p.x, p.y + 6, 1.5f);
        } else {
            g.drawText(tab.label, box, Justification::centred);
        }
    }
    g.setColour(palette.dockSurface);
    g.fillRect(0.f, strip.getBottom(), strip.getWidth(), jmax(0.f, bottom - strip.getBottom()));
    if (shared) {
        return;
    }
    if (id < 0) {
        paintTrack(g);
        g.setColour(palette.mutedText);
        g.drawText(primary() < 0 ? "Select a note to edit expression" : "Choose + to add a modulation curve",
                grid, Justification::centred);
        return;
    }
    const auto bounds = span(primary());
    const auto ink = colour(id);
    g.setFont(FontOptions(12.f));
    for (int i = 0; i <= 4; ++i) {
        if ((i % 2 && grid.getHeight() < 85) || (i == 2 && grid.getHeight() < 42)) {
            continue;
        }
        const auto y = grid.getY() + grid.getHeight() * i * .25f;
        const auto label = id >= VoiceModulation::firstUtility
                ? String(i < 2 ? "+" : "") + String(100 - i * 50) + "%" : String(roundToInt(127.f * (1.f - .25f * i)));
        g.setColour(i == 2 ? palette.text : palette.mutedText);
        g.drawText(label, 0, roundToInt(y) - 8, roundToInt(grid.getX()) - 10, 16, Justification::centredRight);
        g.setColour(palette.grid.withAlpha(i == 2 ? .26f : .12f));
        g.drawHorizontalLine(roundToInt(y), grid.getX(), grid.getRight());
    }
    Graphics::ScopedSaveState clip(g);
    g.reduceClipRegion(grid.expanded(1, 12).getSmallestIntegerContainer());
    for (int step = editor.firstGridStep(); step <= editor.lastGridStep(); ++step) {
        const float x = editor.xForTime(step * editor.gridStep());
        g.setColour(palette.grid.withAlpha(step % 16 == 0 ? .28f : step % 4 == 0 ? .16f : .06f));
        g.drawVerticalLine(roundToInt(x), strip.getBottom(), bottom);
    }
    g.setColour(ink.withAlpha(.035f));
    g.fillRect(bounds.expanded(0, 12));
    g.setColour(ink.withAlpha(.36f));
    for (float x : { bounds.getX(), bounds.getRight() }) {
        g.drawVerticalLine(roundToInt(x), strip.getBottom(), bottom);
    }
    paintTrack(g);
    for (auto trace : traces()) {
        paintTrace(g, trace, trace.note == primary() && trace.id == id);
    }
    if (action == Box) {
        const Area selection(origin, pointer);
        g.setColour(palette.focus.withAlpha(.16f));
        g.fillRect(selection);
        g.setColour(palette.focus);
        g.drawRect(selection, 1.f);
    } else if (preview) {
        g.setColour(palette.text.withAlpha(.77f));
        for (const auto& knot : projected()) {
            g.drawEllipse(Area(11, 11).withCentre(position(primary(), knot)), 1.5f);
        }
    }
    if (hovered.trace.note >= 0 && (grid.expanded(8).contains(pointer) || action == Move) && action != Box) {
        const auto trace = hovered.trace;
        const auto area = span(trace.note);
        const auto time = shape(trace.note).source((pointer.x - area.getX()) / area.getWidth());
        const auto& lane = *curve(trace);
        const bool point = !hovered.grip && hovered.point >= 0 && trace.note == primary() && trace.id == id;
        const auto level = point ? lane.points[hovered.point].pitch : lane.pitchAt(time);
        String value;
        if (trace.id < VoiceModulation::firstUtility) {
            value = String(roundToInt((level + 1) * 63.5f));
        } else {
            const int tenths = roundToInt(level * 1000.f);
            const auto number = tenths % 10 == 0 ? String(tenths / 10) : String(tenths / 10., 1);
            value = (tenths > 0 ? "+" : "") + number + "%";
        }
        const auto label = voiceName(trace.note) + "   " + name(trace.id) + "   " + value;
        const auto width = GlyphArrangement::getStringWidth(g.getCurrentFont(), label) + 18;
        const auto box = Area(width, 21).withPosition(pointer.x + 12, pointer.y - 29).constrainedWithin(grid);
        g.setColour(palette.dockSurface.withAlpha(.96f));
        g.fillRoundedRectangle(box, 3);
        g.setColour(colour(trace.id));
        g.drawText(label, box, Justification::centred);
    }
}

}
