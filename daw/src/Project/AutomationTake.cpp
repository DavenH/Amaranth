#include "Project/AutomationTake.h"
#include "Midi/ControlCurve.h"
#include "Midi/PatternControlScheduler.h"

namespace Daw {

using namespace juce;

void AutomationTake::sort(Points& points) {
    std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) {
        return a.timeSeconds < b.timeSeconds;
    });
}

double AutomationTake::timestamp(double clock, double elapsed, double block) const {
    // Retain the spacing of mouse events landing in the same audio block.
    if (!kept.empty() && elapsed > 0.) {
        const auto gesture = kept.front().timeSeconds + elapsed;
        if (std::abs(gesture - clock) <= block) {
            return gesture;
        }
    }
    return clock;
}

void AutomationTake::sample(Point point) {
    if (!kept.empty() && point.timeSeconds <= kept.back().timeSeconds) {
        return;
    }
    // Each removed sample constrains the slope from the last fixed vertex.
    // If the new endpoint violates any constraint, pin the previous endpoint.
    constexpr double tolerance = 1.;
    if (kept.size() >= 2) {
        const auto& anchor = kept[kept.size() - 2];
        const double span = point.timeSeconds - anchor.timeSeconds;
        const double slope = (point.value - anchor.value) / span;
        if (slope >= minimumSlope && slope <= maximumSlope) {
            minimumSlope = jmax(minimumSlope, slope - tolerance / span);
            maximumSlope = jmin(maximumSlope, slope + tolerance / span);
            kept.back() = point;
            return;
        }
    }
    if (!kept.empty()) {
        const double span = point.timeSeconds - kept.back().timeSeconds;
        const double delta = point.value - kept.back().value;
        minimumSlope = (delta - tolerance) / span;
        maximumSlope = (delta + tolerance) / span;
    }
    kept.push_back(point);
}

static auto after(const AutomationTake::Points& points, double seconds) {
    return std::upper_bound(points.begin(), points.end(), seconds,
            [](double t, const AutomationTake::Point& p) { return t < p.timeSeconds; });
}

int AutomationTake::valueAt(const Points& source, double seconds) {
    const auto right = after(source, seconds);
    if (right == source.begin()) {
        return source.empty() ? 0 : source.front().value;
    }
    const auto& left = *std::prev(right);
    return right == source.end() ? left.value : Amaranth::ControlCurve::value(left, *right, seconds);
}

AutomationTake AutomationTake::slice(Range<double> seconds) const {
    AutomationTake part;
    if (kept.empty()) {
        return part;
    }
    const double start = jmax(seconds.getStart(), kept.front().timeSeconds);
    const double end = jmin(seconds.getEnd(), kept.back().timeSeconds);
    if (start > end) {
        return part;
    }
    const auto add = [&](double time, int value) {
        part.kept.push_back({ kept.front().controller, value, time - seconds.getStart() });
    };
    add(start, valueAt(kept, start));
    for (auto it = after(kept, start); it != kept.end() && it->timeSeconds < end; ++it) {
        add(it->timeSeconds, it->value);
    }
    if (end > start) {
        add(end, valueAt(kept, end));
    }
    return part;
}

var AutomationTake::edit(Tree clip, const Points& source, double tempo) const {
    Phrase result;
    const double scale = 60. / tempo;
    result.tempoBpm = tempo;
    result.controls = splice(source, (double) clip["lengthBeats"] * scale);
    for (auto& point : result.controls) {
        point.timeSeconds = jmax(0., point.timeSeconds + (double) clip["offset"] * scale);
    }
    return object({ { "type", "setCCLane" }, { "clipId", clip["id"] }, { "cc", events(result)["cc"] },
            { "makeUnique", true }, { "keepSelection", true } });
}

// On a retained interval the exponential scales with warped time. Normalising
// the linear denominator of the time map gives the new skew.
static void retainCurve(AutomationTake::Point& point, const AutomationTake::Point& source,
        double from, double to) {
    const double skew = source.skew;
    const auto retained = source.bend.retained(from, to);
    from = source.bend.value(from);
    to = source.bend.value(to);
    point.bend = retained;
    const double span = Amaranth::ControlCurve::warp(to, skew) - Amaranth::ControlCurve::warp(from, skew);
    point.curve = source.curve * span;
    point.skew = skew * (to - from) / (1. + skew * (1. - from - to));
}

AutomationTake::Points AutomationTake::splice(const Points& source, double duration) const {
    if (kept.empty()) {
        return source;
    }
    if (source.empty()) {
        return kept;
    }
    const double start = kept.front().timeSeconds;
    const double end = kept.back().timeSeconds;
    const auto first = std::lower_bound(source.begin(), source.end(), start,
            [](const Point& p, double t) { return p.timeSeconds < t; });
    const auto last = after(source, end);
    Points result(source.begin(), first);

    // Return to the old curve within one scheduler tick.
    constexpr double tick = Amaranth::PatternControlScheduler::stepSeconds;
    const int cc = kept.front().controller;
    const double left = jmax(0., start - tick);
    if (left < start && (result.empty() || result.back().timeSeconds < left)) {
        if (!result.empty() && first != source.end()) {
            auto& previous = result.back();
            const double to = (left - previous.timeSeconds) / (first->timeSeconds - previous.timeSeconds);
            retainCurve(previous, previous, 0., to);
        }
        result.push_back({ cc, valueAt(source, left), left });
    }
    result.insert(result.end(), kept.begin(), kept.end());
    const double right = jmin(duration, end + tick);
    if (right > end && (last == source.end() || last->timeSeconds > right)) {
        Point resume { cc, valueAt(source, right), right };
        if (last != source.begin() && last != source.end()) {
            const auto& previous = *std::prev(last);
            const double from = (right - previous.timeSeconds) / (last->timeSeconds - previous.timeSeconds);
            retainCurve(resume, previous, from, 1.);
        }
        result.push_back(resume);
    }
    result.insert(result.end(), last, source.end());
    return result;
}

}
