#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

int Workspace::xAt(double beat) const {
    return laneStart() + roundToInt((beat - firstBeat) * (timeline.getWidth() - laneStart()) / span);
}

float Workspace::playheadX(double beat) const {
    return laneStart() + 0.5f + (float) ((beat - firstBeat) * (timeline.getWidth() - laneStart()) / span);
}

double Workspace::beatAt(int x) const {
    return firstBeat + (x - laneStart()) * span / (timeline.getWidth() - laneStart());
}

void Workspace::zoomTimeline(double factor, double anchor) {
    if (factor > 0.) {
        waveforms.zooming();
        const double previous = span;
        span = jlimit(2., 512., span / factor);
        firstBeat = jmax(0., firstBeat + (previous - span) * jlimit(0., 1., anchor));
        repaint(timeline);
    }
}

void Workspace::mouseMagnify(const MouseEvent& e, float factor) {
    if (timeline.contains(e.getPosition()) && e.x >= laneStart()) {
        zoomTimeline(factor, (e.position.x - laneStart()) / (timeline.getWidth() - laneStart()));
    }
}

void Workspace::scrub(int x) {
    const auto beat = beatAt(jlimit(laneStart(), timeline.getRight(), x));
    send(object({ { "type", "seek" }, { "beat", beat } }));
    updatePlayhead(session.audiblePosition());
    updateMixer();
}

double Workspace::gridStep() const {
    const double pixels = (timeline.getWidth() - laneStart()) / span;
    return pixels < 18. ? 4. : pixels < 48. ? 1. : pixels < 96. ? 0.5 : 0.25;
}

double Workspace::snapBeat(double beat, bool free) const {
    const double step = gridStep();
    return free ? beat : step * std::round(beat / step);
}

Workspace::Area Workspace::loopStrip() const {
    return timeline.withTrimmedLeft(laneStart()).withHeight(ruler).withTrimmedTop(ruler - 10);
}

void Workspace::paintRuler(Graphics& g) {
    const auto strip = loopStrip();
    g.setColour(palette.strongBorder.withAlpha(0.18f));
    g.fillRect(strip);
    g.setFont(FontOptions(12.f));
    for (int i = (int) firstBeat / 4; i <= (firstBeat + span) / 4; ++i) {
        const int x = xAt(i * 4);
        g.setColour(i % 4 ? palette.mutedText : palette.text);
        if (span <= 112 || i % 4 == 0) {
            g.drawText(String(i + 1), x + 5, header, 40, ruler - strip.getHeight(), Justification::centredLeft);
        }
        g.setColour(palette.strongBorder.withAlpha(i % 4 ? 0.13f : 0.28f));
        g.drawVerticalLine(x, (float) header, (float) timeline.getBottom());
    }
    const auto root = session.project();
    const bool preview = gesture == Gesture::Loop && !loopPreview.isEmpty();
    if (!preview && !(bool) root["loop"]) {
        return;
    }
    const auto range = preview ? loopPreview : Range<double>(root["loopStart"], root["loopEnd"]);
    const int left = xAt(range.getStart());
    const int right = xAt(range.getEnd());
    const auto bar = strip.withX(left).withWidth(jmax(1, right - left));
    g.setColour(palette.patternAutomation.withAlpha(0.55f));
    g.fillRect(bar.reduced(0, 2));
    g.setColour(palette.patternAutomation);
    const int grip = jmin(5, bar.getWidth());
    g.fillRect(bar.withWidth(grip));
    g.fillRect(bar.withWidth(grip).withRightX(right));
}

std::optional<double> Workspace::oppositeLoopEdge(int x) const {
    const auto root = session.project();
    if ((bool) root["loop"]) {
        const double start = root["loopStart"];
        const double end = root["loopEnd"];
        const int left = std::abs(x - xAt(start));
        const int right = std::abs(x - xAt(end));
        if (jmin(left, right) <= 6) {
            return left <= right ? end : start;
        }
    }
    return {};
}

void Workspace::rulerDown(const MouseEvent& e) {
    if (!e.mods.isShiftDown() && !loopStrip().contains(e.getPosition())) {
        gesture = Gesture::Scrub;
        scrub(e.x);
        return;
    }
    gesture = Gesture::Loop;
    loopPreview = {};
    loopAnchor = snapBeat(beatAt(e.x), e.mods.isAltDown());
    if (!e.mods.isShiftDown()) {
        loopAnchor = oppositeLoopEdge(e.x).value_or(loopAnchor);
    }
}

void Workspace::dragLoop(const MouseEvent& e) {
    const int x = jlimit(laneStart(), timeline.getRight(), e.x);
    const double beat = snapBeat(beatAt(x), e.mods.isAltDown());
    loopPreview = Range<double>::between(loopAnchor, beat);
    repaint(loopStrip());
}

void Workspace::commitLoop() {
    gesture = Gesture::None;
    repaint(loopStrip());
    if (loopPreview.getLength() < 0.0625) {
        return;
    }
    const auto start = loopPreview.getStart();
    send(object({ { "type", "setLoop" }, { "enabled", true },
            { "startBeat", start }, { "endBeat", loopPreview.getEnd() } }));
    if (!loopPreview.contains(session.audibleBeat())) {
        seekTimeline(start);
    }
}

}
