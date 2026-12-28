#include "Midi/PatternControlScheduler.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Midi/ControlCurve.h"

namespace Amaranth {

void PatternControlScheduler::reset(
        std::vector<PresetMidiControl> nextPoints,
        int nextController,
        double nextDurationSeconds) {
    points = std::move(nextPoints);
    const auto earlier = [](const PresetMidiControl& first, const PresetMidiControl& second) {
        return first.timeSeconds < second.timeSeconds;
    };
    if (!std::is_sorted(points.begin(), points.end(), earlier)) {
        std::stable_sort(points.begin(), points.end(), earlier);
    }
    controller = nextController;
    durationSeconds = nextDurationSeconds;
    seekTo(0.0);
}

void PatternControlScheduler::seekTo(double elapsedSeconds) {
    nextTimeSeconds = juce::jlimit(0.0, durationSeconds, elapsedSeconds);
    nextStep = (size_t) std::floor(nextTimeSeconds / stepSeconds) + 1;
    const auto next = std::upper_bound(points.begin(), points.end(), nextTimeSeconds,
            [](double time, const PresetMidiControl& point) { return time < point.timeSeconds; });
    segment = next == points.begin() ? 0 : (size_t) std::distance(points.begin(), next) - 1;
    lastValue = -1;
}

bool PatternControlScheduler::scheduleUntil(
        double elapsedSeconds,
        double startSeconds,
        MidiEventSink& sink) {
    if (points.empty()) {
        return true;
    }
    const double horizon = juce::jmin(elapsedSeconds, durationSeconds);
    while (nextTimeSeconds <= horizon) {
        const double time = nextTimeSeconds;
        while (segment + 1 < points.size()
                && points[segment + 1].timeSeconds <= time) {
            ++segment;
        }

        const auto& first = points[segment];
        const int value = segment + 1 < points.size()
                ? ControlCurve::value(first, points[segment + 1], time) : first.value;
        if (value != lastValue) {
            if (!sink.enqueueMidiMessageAt(
                    juce::MidiMessage::controllerEvent(1, controller, value),
                    MidiEventSource::PatternPlayback,
                    startSeconds + time)) {
                return false;
            }
            lastValue = value;
        }
        nextTimeSeconds = (double) nextStep++ * stepSeconds;
    }
    return true;
}

}
