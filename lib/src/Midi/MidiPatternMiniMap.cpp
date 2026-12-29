#include <algorithm>

#include "Midi/MidiPatternMiniMap.h"

#include "Midi/ControlCurveView.h"

namespace Amaranth::MidiPatternMiniMap {

juce::Range<int> pitchRange(
        const PresetMidiSequence& sequence, int minimumSpan, int margin) {
    if (sequence.notes.empty()) {
        return { 0, 128 };
    }
    int lowest = sequence.notes.front().pitch;
    int highest = lowest;
    for (const auto& note : sequence.notes) {
        lowest = juce::jmin(lowest, note.pitch);
        highest = juce::jmax(highest, note.pitch);
    }
    return pitchRange(lowest, highest, minimumSpan, margin);
}

juce::Range<int> pitchRange(int lowest, int highest, int minimumSpan, int margin) {
    lowest = juce::jmax(0, lowest - margin);
    highest = juce::jmin(127, highest + margin);
    if (highest - lowest + 1 < minimumSpan) {
        const int centre = (lowest + highest) / 2;
        lowest = juce::jlimit(0, 128 - minimumSpan, centre - minimumSpan / 2);
        highest = lowest + minimumSpan - 1;
    }
    return { lowest, highest + 1 };
}

void paintNotes(
        juce::Graphics& graphics,
        const PresetMidiSequence& sequence,
        juce::Rectangle<float> bounds,
        juce::Range<int> pitches, juce::Colour colour,
        const std::array<juce::Colour, 12>* pitchesByClass) {
    juce::Graphics::ScopedSaveState save(graphics);
    graphics.reduceClipRegion(bounds.toNearestInt());
    for (const auto& note : sequence.notes) {
        const float x = bounds.getX() + bounds.getWidth()
                * (float) (note.startSeconds / sequence.durationSeconds);
        const float width = juce::jmax(2.f, bounds.getWidth()
                * (float) (note.durationSeconds / sequence.durationSeconds));
        const float y = bounds.getBottom() - bounds.getHeight()
                * ((float) (note.pitch - pitches.getStart()) + 0.5f)
                / (float) pitches.getLength();
        const auto tint = pitchesByClass ? (*pitchesByClass)[note.pitch % 12] : colour;
        graphics.setColour(tint.withAlpha(
                0.55f + 0.42f * note.velocity / 127.f));
        graphics.fillRoundedRectangle({ x, y - 1.5f, width, 3.f }, 1.5f);
    }
}

void paintControls(
        juce::Graphics& graphics,
        const PresetMidiSequence& sequence,
        juce::Rectangle<float> bounds,
        int controller, juce::Colour colour) {
    juce::Graphics::ScopedSaveState save(graphics);
    if (sequence.controls.empty() || sequence.durationSeconds <= 0. || bounds.isEmpty()
            || !graphics.reduceClipRegion(bounds.toNearestInt())) {
        return;
    }
    std::vector<const PresetMidiControl*> points;
    points.reserve(sequence.controls.size());
    for (const auto& control : sequence.controls) {
        if (control.controller == controller) {
            points.push_back(&control);
        }
    }
    const auto earlier = [](const auto* first, const auto* second) {
        return first->timeSeconds < second->timeSeconds;
    };
    if (!std::is_sorted(points.begin(), points.end(), earlier)) {
        std::stable_sort(points.begin(), points.end(), earlier);
    }
    const auto seconds = [&](int x) {
        return (x - bounds.getX()) * sequence.durationSeconds / bounds.getWidth();
    };
    graphics.setColour(colour.withAlpha(0.84f));
    ControlCurve::paintStrips(graphics, [&](int from, int to) {
        const auto range = ControlCurve::visibleVertices(points, seconds(from - 2), seconds(to + 2),
                [](const auto* point) { return point->timeSeconds; });
        juce::Path path;
        for (size_t index = range.getStart(); index < range.getEnd(); ++index) {
            const auto& point = *points[index];
            const float x = bounds.getX() + bounds.getWidth()
                    * (float) (point.timeSeconds / sequence.durationSeconds);
            const float y = bounds.getBottom() - bounds.getHeight()
                    * point.value / 127.f;
            if (index == range.getStart()) {
                path.startNewSubPath(index == 0 ? juce::jmin(bounds.getX(), x) : x, y);
                path.lineTo(x, y);
            } else {
                ControlCurve::append(path, { x, y }, *points[index - 1]);
            }
            if (index + 1 == points.size() && x < bounds.getRight()) {
                path.lineTo(bounds.getRight(), y);
            }
        }
        graphics.strokePath(path, juce::PathStrokeType(1.1f));
    });
    if (points.size() == 1) {
        const auto& point = *points.front();
        const float x = bounds.getX() + bounds.getWidth()
                * (float) (point.timeSeconds / sequence.durationSeconds);
        const float y = bounds.getBottom() - bounds.getHeight()
                * point.value / 127.f;
        graphics.fillEllipse(x - 1.5f, y - 1.5f, 3.f, 3.f);
    }
}

// The recorder can replace its provisional endpoint. All preceding points
// are fixed, so each finished segment needs rasterising only once.
void RecordingTrace::paint(juce::Graphics& g, const std::vector<PresetMidiControl>& points,
        juce::Rectangle<float> area, juce::Range<double> seconds, bool handles) {
    using namespace juce;
    if (points.empty() || area.isEmpty() || seconds.isEmpty()) {
        *this = {};
        return;
    }
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto size = area.withZeroOrigin().transformedBy(AffineTransform::scale(scale)).getSmallestIntegerContainer();
    if (layer.getBounds() != size || window != seconds || rendered >= points.size()
            || start != points.front().timeSeconds) {
        layer = Image(Image::ARGB, size.getWidth(), size.getHeight(), true);
        start = points.front().timeSeconds;
        window = seconds;
        rendered = 0;
    }
    const auto position = [&](size_t index) {
        const auto& point = points[index];
        return area.getRelativePoint((float) ((point.timeSeconds - seconds.getStart()) / seconds.getLength()),
                1.f - point.value / 127.f);
    };
    const auto draw = [&](Graphics& target, size_t index) {
        const auto point = position(index);
        if (index > 0) {
            target.drawLine({ position(index - 1), point }, handles ? 1.6f : 1.2f);
        }
        if (handles) {
            target.fillEllipse(point.x - 2.5f, point.y - 2.5f, 5.f, 5.f);
        }
    };
    if (rendered + 1 < points.size()) {
        Graphics ink(layer);
        ink.addTransform(AffineTransform::translation(-area.getX(), -area.getY()).scaled(scale));
        ink.setColour(CanvasChromePalette::destructive);
        while (rendered + 1 < points.size()) {
            draw(ink, rendered++);
        }
    }
    g.setOpacity(1.f);
    g.drawImageTransformed(layer, AffineTransform::scale(1.f / scale).translated(area.getX(), area.getY()));
    g.setColour(CanvasChromePalette::destructive);
    draw(g, points.size() - 1);
}

}
