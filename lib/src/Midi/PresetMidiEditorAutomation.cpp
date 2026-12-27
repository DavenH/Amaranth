#include "Midi/PresetMidiEditor.h"
#include "Midi/ControlCurveView.h"
#include "Midi/CanvasChromePalette.h"

namespace Amaranth {

using namespace juce;

static bool isProvisional(int index, Span<const PresetMidiEditor::ControlRegion> regions) {
    return index >= 0 && (regions.empty() || (size_t) index >= regions.back().first + regions.back().count);
}

static ControlCurve::Controls regionPoints(ControlCurve::Controls points,
        const PresetMidiEditor::ControlRegion& region) {
    if (region.count == 0) {
        return {};
    }
    return { points.data() + region.first, region.count };
}

bool PresetMidiEditor::updateControlLayer(Span<const PresetMidiControl> points, Span<const ControlRegion> regions) {
    if (regions.size() != controlRegions.size()) {
        return false;
    }
    const auto fits = [](const ControlRegion& region, size_t size) {
        return region.first <= size && region.count <= size - region.first;
    };
    const auto sameEdge = [](const auto& a, const auto& b) {
        return a && b ? ControlCurve::samePoint(*a, *b) : !a && !b;
    };
    for (size_t i = 0; i < regions.size(); ++i) {
        const auto& region = regions[i];
        const auto& old = controlRegions[i];
        if (old.controller != region.controller || old.seconds != region.seconds
                || !fits(old, sequence.controls.size()) || !fits(region, points.size())) {
            return false;
        }
        if (controlLayer.isNull()) {
            continue;
        }
        if (!sameEdge(old.before, region.before) || !sameEdge(old.after, region.after)) {
            // A point outside a trim can change the curve at either edge.
            invalidateControls(region.seconds);
            continue;
        }
        // Counts and offsets can shift independently for each linked placement.
        const auto span = ControlCurve::changedSpan(regionPoints(sequence.controls, old),
                regionPoints(points, region), region.seconds);
        if (span) {
            invalidateControls(*span);
        }
    }
    return true;
}

void PresetMidiEditor::invalidateControls(Range<double> seconds) {
    if (controlLayer.isNull()) {
        return;
    }
    // Allow for the hover halo, stroke joins and antialiasing.
    const Range<int> columns(roundToInt(xForTime(seconds.getStart())) - 9,
            roundToInt(xForTime(seconds.getEnd())) + 9);
    dirtyColumns = dirtyColumns.isEmpty() ? columns : dirtyColumns.getUnionWith(columns);
}

void PresetMidiEditor::invalidateHandle(int index) {
    if (isPositiveAndBelow(index, (int) sequence.controls.size())) {
        const auto time = sequence.controls[(size_t) index].timeSeconds;
        invalidateControls({ time, time });
    }
}

void PresetMidiEditor::invalidateMove(int index, double previousTime) {
    if (controlLayer.isNull()) {
        return;
    }
    const auto& point = sequence.controls[(size_t) index];
    const auto span = Range<double>::between(previousTime, point.timeSeconds);
    // A new point is appended outside the published ranges until mouse-up.
    // It can cross a gap into another clip on the same controller.
    const bool added = isProvisional(index, controlRegions);
    auto damage = span;
    for (const auto& region : controlRegions) {
        if (added) {
            if (region.controller != point.controller
                    || !(region.seconds.contains(previousTime) || region.seconds.contains(point.timeSeconds))) {
                continue;
            }
        } else if ((size_t) index < region.first || (size_t) index >= region.first + region.count) {
            continue;
        }
        const auto points = regionPoints(sequence.controls, region);
        damage = damage.getUnionWith(ControlCurve::neighbouringSpan(points, span, region.seconds));
    }
    invalidateControls(damage);
}

void PresetMidiEditor::clearControlGesture() {
    if (hoveredSegment) {
        invalidateControls(hoveredSegment->seconds);
    }
    if (activeSegment) {
        invalidateControls(activeSegment->seconds);
    }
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
    if (!controlRegions.empty() && isProvisional(activeControl, controlRegions)) {
        const auto& point = sequence.controls[(size_t) activeControl];
        if (point.controller == region.controller && region.seconds.contains(point.timeSeconds)) {
            vertices.push_back({ &point, activeControl });
        }
    }
    if (region.after) {
        vertices.push_back({ &*region.after, -1 });
    }
    const auto earlier = [](const Vertex& first, const Vertex& second) {
        return first.point->timeSeconds < second.point->timeSeconds;
    };
    if (!std::is_sorted(vertices.begin(), vertices.end(), earlier)) {
        std::stable_sort(vertices.begin(), vertices.end(), earlier);
    }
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
            ControlCurve::append(path, b, start.point->curve, start.point->skew);
            Point<float> nearest;
            path.getNearestPoint(position, nearest);
            if (nearest.getDistanceFrom(position) <= 5.f) {
                return Segment { i, start.index, jlimit(0.01f, 0.99f, (nearest.x - a.x) / (b.x - a.x)),
                        b.x - a.x, b.y - a.y, start.point->curve, start.point->skew,
                        { start.point->timeSeconds, vertices[j].point->timeSeconds } };
            }
        }
    }
    return {};
}

PresetMidiControl& PresetMidiEditor::segmentStart() {
    const auto& segment = *activeSegment;
    return segment.index < 0 ? *controlRegions[segment.region].before
            : sequence.controls[(size_t) segment.index];
}

static double bendAt(double t, double original, double delta) {
    if (delta == 0.) {
        return original;
    }
    const double target = ControlCurve::fraction(t, original) + delta;
    if (std::abs(target - t) < 0.012) {
        return 0.;
    }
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
    return (low + high) * 0.5;
}

void PresetMidiEditor::bendSegment(Point<float> position) {
    const auto delta = position - gestureStart;
    const bool horizontal = std::abs(delta.x) >= 2.f;
    const bool vertical = std::abs(delta.y) >= 2.f;
    if (!bending && !horizontal && !vertical) {
        return;
    }
    bending = true;
    const auto& segment = *activeSegment;
    auto& point = segmentStart();
    // Keep the grabbed exponential progress u under the pointer at its new x.
    const double u = ControlCurve::warp(segment.progress, segment.originalSkew);
    const double x = jlimit(0., 1., segment.progress + delta.x / segment.width);
    const double skew = (x - u) / (x + u - 2. * x * u);
    invalidateControls(segment.seconds);
    point.skew = segment.originalSkew;
    if (horizontal) {
        point.skew = std::abs(x - u) * segment.width < 2. ? 0.
                : jlimit(-ControlCurve::skewLimit, ControlCurve::skewLimit, skew);
    }
    point.curve = bendAt(u, segment.originalBend, vertical ? delta.y / segment.height : 0.);
    repaint();
}

void PresetMidiEditor::finishSegment() {
    const auto segment = *activeSegment;
    const auto point = segmentStart();
    invalidateControls(segment.seconds);
    activeSegment.reset();
    if (!bending) {
        editControl(gestureStart, controlRegions[segment.region].controller);
    } else if (point.curve != segment.originalBend || point.skew != segment.originalSkew) {
        onCurveEdit(segment.region, segment.index, point.curve, point.skew);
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
