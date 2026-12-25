#include "Project/AutomationFit.h"
#include "Midi/ControlCurve.h"

namespace Daw::AutomationFit {

using namespace juce;
namespace Curve = Amaranth::ControlCurve;

Points window(const var& events, const std::set<int>& selected) {
    Points points;
    if (selected.empty()) {
        return points;
    }
    const double first = events[*selected.begin()]["beat"];
    Range<double> range(first, first);
    for (int index : selected) {
        range = range.getUnionWith((double) events[index]["beat"]);
    }
    for (int i = 0; i < events.size(); ++i) {
        const auto& event = events[i];
        const double beat = event["beat"];
        if (beat >= range.getStart() && beat <= range.getEnd()) {
            points.push_back({ beat, event["value"], event["curve"], i, selected.count(i) != 0 });
        }
    }
    std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) {
        return a.beat < b.beat;
    });
    return points;
}

var replace(const var& events, const Points& source, const Points& fit) {
    auto edited = *events.getArray();
    for (const auto& point : source) {
        edited.set(point.event, var());
    }
    for (const auto& point : fit) {
        auto event = events[point.event];
        if ((double) event["curve"] != point.curve) {
            event = event.clone();
            event.getDynamicObject()->setProperty("curve", point.curve);
        }
        edited.set(point.event, event);
    }
    auto last = std::remove_if(edited.begin(), edited.end(), [](const var& event) { return event.isVoid(); });
    edited.resize((int) (last - edited.begin()));
    return edited;
}

namespace {

double initialSlope(double delta, double bend) {
    return bend == 0. ? delta : delta * bend / std::expm1(bend);
}

struct Error {
    double low = 0.;
    double high = 0.;

    void include(double difference) {
        low = jmin(low, difference);
        high = jmax(high, difference);
    }

    double peak() const { return jmax(high, -low); }
};

// On each original interval both derivatives are exponentials, so they
// coincide at most once unless parallel. Check that interior extremum too.
Error measure(const Point* first, const Point* last, double bend, double tolerance) {
    const double span = last->beat - first->beat;
    const double delta = last->value - first->value;
    const double slope = initialSlope(delta, bend);
    Error error;
    for (auto p = first; p < last; ++p) {
        const double t = (p->beat - first->beat) / span;
        const double width = (p[1].beat - p->beat) / span;
        const auto difference = [&](double u) {
            return first->value + delta * Curve::fraction(t + u * width, bend)
                    - p->value - (p[1].value - p->value) * Curve::fraction(u, p->curve);
        };
        error.include(difference(0.));
        const double rate = bend * width - p->curve;
        const double oldSlope = initialSlope(p[1].value - p->value, p->curve);
        if (rate != 0. && slope * oldSlope > 0.) {
            const double u = (std::log(oldSlope / (slope * width)) - bend * t) / rate;
            if (u > 0. && u < 1.) {
                error.include(difference(u));
            }
        }
        if (error.low < -tolerance && error.high > tolerance) {
            break;
        }
    }
    return error;
}

struct Segment {
    double error;
    double bend;
};

Segment bestSegment(const Point* first, const Point* last, double tolerance) {
    Segment best { std::numeric_limits<double>::infinity(), 0. };
    double low = -Curve::limit;
    double high = Curve::limit;
    // Increasing bend lowers every interior value of a rise, and raises
    // every interior value of a fall. Balance the two signed extremes.
    for (int step = 0; step < 32; ++step) {
        const double bend = (low + high) * 0.5;
        const auto error = measure(first, last, bend, tolerance);
        if (error.peak() < best.error) {
            best = { error.peak(), bend };
        }
        if (first->value == last->value || (error.low < -tolerance && error.high > tolerance)
                || std::abs(error.high + error.low) < 1.e-10) {
            break;
        }
        if ((error.high + error.low) * (last->value - first->value) > 0.) {
            low = bend;
        } else {
            high = bend;
        }
    }
    return best;
}

struct Route {
    size_t count;
    size_t previous;
    double bend;
    double peak;
};

// A single exponential is monotone. Once a suffix has both a rise and
// a fall beyond the tolerance bands, no earlier start can cover it either.
bool bestRoute(const Point* points, std::vector<Route>& routes, size_t end, double tolerance,
        const std::function<bool()>& cancelled) {
    const auto& previous = routes[end - 1];
    auto& best = routes[end];
    best = { previous.count + 1, end - 1, points[end - 1].curve, previous.peak };
    double minValue = points[end].value;
    double maxValue = minValue;
    bool rising = true;
    bool falling = true;
    for (size_t i = end; i-- > 0;) {
        if (cancelled && cancelled()) {
            return false;
        }
        const int value = points[i].value;
        rising &= value - tolerance <= minValue;
        falling &= value + tolerance >= maxValue;
        if (!rising && !falling) {
            break;
        }
        const bool reachable = (rising && value <= minValue) || (falling && value >= maxValue);
        minValue = jmin(minValue, value + tolerance);
        maxValue = jmax(maxValue, value - tolerance);
        const size_t count = routes[i].count + 1;
        if (!reachable || i == end - 1 || count > best.count
                || (count == best.count && routes[i].peak >= best.peak)) {
            continue;
        }
        const auto segment = bestSegment(points + i, points + end, tolerance);
        const double peak = jmax(routes[i].peak, segment.error);
        if (peak <= tolerance && (count < best.count || peak < best.peak)) {
            best = { count, i, segment.bend, peak };
        }
    }
    return true;
}

// Each original edge is feasible. Minimise retained points, then worst
// error. Only one predecessor per endpoint is needed for reconstruction.
bool appendFit(Points& result, const Point* points, size_t end, double tolerance,
        const std::function<bool()>& cancelled) {
    if (end == 1) {
        result.push_back(points[end]);
        return true;
    }
    const auto direct = bestSegment(points, points + end, tolerance);
    if (direct.error <= tolerance) {
        result.back().curve = direct.bend;
        result.push_back(points[end]);
        return true;
    }
    std::vector<Route> routes(end + 1);
    for (size_t j = 1; j <= end; ++j) {
        if (!bestRoute(points, routes, j, tolerance, cancelled)) {
            return false;
        }
    }
    const size_t start = result.size() - 1;
    result.resize(start + routes[end].count + 1);
    result.back() = points[end];
    for (size_t j = end; j > 0; j = routes[j].previous) {
        const auto& route = routes[j];
        auto& point = result[start + route.count - 1];
        point = points[route.previous];
        point.curve = route.bend;
    }
    return true;
}

}

Points simplify(const Points& source, double tolerance, bool preserveTurns,
        const std::function<bool()>& cancelled) {
    if (source.size() < 3) {
        return source;
    }
    // Allow for roundoff when a constraint falls exactly on a CC boundary.
    tolerance += 1.e-9;
    std::vector<bool> pin(source.size());
    size_t flatStart = 0;
    for (size_t i = 1; i < source.size(); ++i) {
        const auto& a = source[i - 1];
        const auto& b = source[i];
        if (!a.selected || !b.selected || a.beat == b.beat) {
            pin[i - 1] = pin[i] = true;
        }
        if (a.value != b.value) {
            const bool turn = flatStart == 0 || (a.value - source[flatStart - 1].value) * (b.value - a.value) < 0;
            const bool hold = a.beat - source[flatStart].beat >= 0.25;
            if (preserveTurns && (turn || hold)) {
                pin[flatStart] = pin[i - 1] = true;
            }
            flatStart = i;
        }
    }
    if (preserveTurns) {
        pin[flatStart] = true;
    }
    pin.back() = true;
    Points result { source.front() };
    size_t start = 0;
    for (size_t i = 1; i < source.size(); ++i) {
        if (!pin[i]) {
            continue;
        }
        if ((cancelled && cancelled()) || !appendFit(result, source.data() + start, i - start, tolerance, cancelled)) {
            return {};
        }
        start = i;
    }
    return result;
}

}
