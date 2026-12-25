#include "Midi/PresetMidiEditor.h"
#include "Midi/ControlCurve.h"
#include "Midi/CanvasChromePalette.h"

namespace Amaranth {

using namespace juce;

void PresetMidiEditor::clearControlGesture() {
    hoveredSegment.reset();
    activeSegment.reset();
    bending = false;
    controlBox.reset();
    boxedControls.clear();
}

Point<float> PresetMidiEditor::controlPosition(const PresetMidiControl& point) const {
    const auto grid = controlGrid(point.controller);
    return { xForTime(point.timeSeconds), grid.getBottom() - grid.getHeight() * point.value / 127.f };
}

std::vector<PresetMidiEditor::Vertex> PresetMidiEditor::controlVertices(const ControlRegion& region) const {
    std::vector<Vertex> vertices;
    vertices.reserve(region.count + 2);
    if (region.before) {
        vertices.push_back({ &*region.before, -1 });
    }
    for (size_t i = region.first; i < region.first + region.count && i < sequence.controls.size(); ++i) {
        if (sequence.controls[i].controller == region.controller) {
            vertices.push_back({ &sequence.controls[i], (int) i });
        }
    }
    if (activeControl >= 0 && !controlRegions.empty()
            && (size_t) activeControl >= controlRegions.back().first + controlRegions.back().count) {
        const auto& point = sequence.controls[(size_t) activeControl];
        if (point.controller == region.controller && region.seconds.contains(point.timeSeconds)) {
            vertices.push_back({ &point, activeControl });
        }
    }
    if (region.after) {
        vertices.push_back({ &*region.after, -1 });
    }
    std::stable_sort(vertices.begin(), vertices.end(), [](const Vertex& a, const Vertex& b) {
        return a.point->timeSeconds < b.point->timeSeconds;
    });
    return vertices;
}

std::optional<PresetMidiEditor::Segment> PresetMidiEditor::segmentAt(Point<float> position) const {
    if (!onCurveEdit) {
        return {};
    }
    const int controller = controllerAt(position);
    if (controller < 0) {
        return {};
    }
    for (size_t i = 0; i < controlRegions.size(); ++i) {
        const auto& region = controlRegions[i];
        if (region.controller != controller || !region.seconds.contains(rawTimeAt(position.x))) {
            continue;
        }
        const auto vertices = controlVertices(region);
        for (size_t j = 1; j < vertices.size(); ++j) {
            const auto& start = vertices[j - 1];
            const auto a = controlPosition(*start.point);
            const auto b = controlPosition(*vertices[j].point);
            if (a.y == b.y || a.x >= b.x || position.x < a.x || position.x > b.x) {
                continue;
            }
            Path path;
            path.startNewSubPath(a);
            ControlCurve::append(path, b, start.point->curve);
            Point<float> nearest;
            path.getNearestPoint(position, nearest);
            if (nearest.getDistanceFrom(position) <= 5.f) {
                return Segment { i, start.index, jlimit(0.01f, 0.99f, (nearest.x - a.x) / (b.x - a.x)),
                        b.y - a.y, start.point->curve };
            }
        }
    }
    return {};
}

double& PresetMidiEditor::activeBend() {
    const auto& segment = *activeSegment;
    return segment.index < 0 ? controlRegions[segment.region].before->curve
            : sequence.controls[(size_t) segment.index].curve;
}

void PresetMidiEditor::bendSegment(float y) {
    const double dy = y - gestureStart.y;
    if (!bending && std::abs(dy) < 2.) {
        return;
    }
    bending = true;
    const auto& segment = *activeSegment;
    // Solve for the exponent at the grabbed fraction, keeping both endpoints fixed.
    const double t = segment.progress;
    const double target = ControlCurve::fraction(t, segment.original) + dy / segment.height;
    double low = -ControlCurve::limit;
    double high = ControlCurve::limit;
    for (int i = 0; i < 16; ++i) {
        const auto middle = (low + high) * 0.5;
        if (ControlCurve::fraction(t, middle) > target) {
            low = middle;
        } else {
            high = middle;
        }
    }
    activeBend() = dy == 0. ? segment.original : std::abs(target - t) < 0.012 ? 0. : (low + high) * 0.5;
    repaint();
}

void PresetMidiEditor::finishSegment() {
    const auto segment = *activeSegment;
    const auto bend = activeBend();
    activeSegment.reset();
    if (!bending) {
        editControl(gestureStart, controlRegions[segment.region].controller);
    } else if (bend != segment.original) {
        onCurveEdit(segment.region, segment.index, bend);
    }
    bending = false;
}

void PresetMidiEditor::updateControlBox(Point<float> position) {
    const auto area = automationBounds();
    controlBox = Rectangle<float>(gestureStart, position).getIntersection(area);
    boxedControls.clear();
    for (size_t i = 0; i < sequence.controls.size(); ++i) {
        if (controlBox->expanded(0.5f).contains(controlPosition(sequence.controls[i]))) {
            boxedControls.insert((int) i);
        }
    }
    repaint();
}

void PresetMidiEditor::paintRecording(Graphics& g, const std::vector<PresetMidiControl>& points) {
    if (points.empty()) {
        trace = {};
        return;
    }
    const auto grid = controlGrid(points.front().controller);
    const auto first = controlPosition(points.front());
    const float right = xForTime(jmax(cursorPosition(), points.back().timeSeconds));
    Graphics::ScopedSaveState clip(g);
    if (!g.reduceClipRegion(grid.getSmallestIntegerContainer())) {
        return;
    }
    {
        Graphics::ScopedSaveState span(g);
        g.reduceClipRegion(Rectangle<float>(first.x, grid.getY(), right - first.x, grid.getHeight())
                .getSmallestIntegerContainer());
        g.fillAll(CanvasChromePalette::dockSurface);
        paintLaneGrid(g, grid, Lane::Automation);
        g.setColour(CanvasChromePalette::destructive.withAlpha(0.07f));
        g.fillRect(grid);
    }
    trace.paint(g, points, grid, Range<double>::withStartAndLength(timeOffset(), visibleDuration()), true);
    const auto last = controlPosition(points.back());
    g.drawLine({ last, last.withX(right) }, 1.6f);
}

}
