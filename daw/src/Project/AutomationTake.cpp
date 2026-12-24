#include "Project/AutomationTake.h"
#include "Midi/ControlCurve.h"
#include "Midi/PatternControlScheduler.h"

namespace Daw {

using namespace juce;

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

    // Return to the old curve within one scheduler tick. Restricting an
    // exponential to a subinterval scales its exponent by the retained span.
    constexpr double tick = Amaranth::PatternControlScheduler::stepSeconds;
    const int cc = kept.front().controller;
    const double left = jmax(0., start - tick);
    if (left < start && (result.empty() || result.back().timeSeconds < left)) {
        if (!result.empty() && first != source.end()) {
            auto& previous = result.back();
            previous.curve *= (left - previous.timeSeconds) / (first->timeSeconds - previous.timeSeconds);
        }
        result.push_back({ cc, valueAt(source, left), left });
    }
    result.insert(result.end(), kept.begin(), kept.end());
    const double right = jmin(duration, end + tick);
    if (right > end && (last == source.end() || last->timeSeconds > right)) {
        double bend = 0.;
        if (last != source.begin() && last != source.end()) {
            const auto& previous = *std::prev(last);
            bend = previous.curve * (last->timeSeconds - right) / (last->timeSeconds - previous.timeSeconds);
        }
        result.push_back({ cc, valueAt(source, right), right, bend });
    }
    result.insert(result.end(), last, source.end());
    return result;
}

}
