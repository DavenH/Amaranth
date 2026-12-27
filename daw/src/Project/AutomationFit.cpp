#include <cmath>

#include "Project/AutomationFit.h"

namespace Daw::AutomationFit {

using namespace juce;
using Amaranth::ControlBend;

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
            points.push_back({ beat, event["value"], i, selected.count(i) != 0, readBend(event["bend"]) });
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
        if (!(readBend(event["bend"]) == point.bend)) {
            event = event.clone();
            event.getDynamicObject()->setProperty("bend", writeBend(point.bend));
        }
        edited.set(point.event, event);
    }
    auto last = std::remove_if(edited.begin(), edited.end(), [](const var& event) { return event.isVoid(); });
    edited.resize((int) (last - edited.begin()));
    return edited;
}

namespace {

// Turns are mandatory anchors. Between anchors the integer CC value can
// change at most 127 times. On a flat stretch a monotone fit has its worst
// error at one end, but every interior knot remains a possible route vertex.
struct Interval {
    const Point* left;
    double slope;
};

struct Witness {
    double time = 0.;
    double level = 0.;
};

struct Error {
    double low = 0.;
    double high = 0.;
    Witness below;
    Witness above;

    void include(Witness point, double difference) {
        if (difference < low) {
            low = difference;
            below = point;
        }
        if (difference > high) {
            high = difference;
            above = point;
        }
    }

    double peak() const { return jmax(high, -low); }
};

struct Segment {
    double error = std::numeric_limits<double>::infinity();
    ControlBend bend;
};

class Run {
    using Iterator = std::vector<Interval>::const_iterator;

public:
    Run(const Point* points, size_t end) {
        for (size_t i = 0; i < end; ++i) {
            const auto& a = points[i];
            const auto& b = points[i + 1];
            if (a.value != b.value) {
                edges.push_back({ &a, (b.value - a.value) / (b.beat - a.beat) });
            }
        }
    }

    Segment fit(const Point* first, const Point* last, double limit) const {
        const double delta = last->value - first->value;
        if (delta == 0.) {
            return { 0., {} };
        }
        const auto begin = std::lower_bound(edges.begin(), edges.end(), first,
                [](const Interval& edge, const Point* p) { return edge.left < p; });
        Segment best;
        // Along the anti-diagonal, increasing x delays every interior value.
        double low = 0.;
        double high = 1.;

        Error previous;
        for (int step = 0; step < 32; ++step) {
            const double x = (low + high) * 0.5;
            const ControlBend bend({ x, 1. - x }, ControlBend::defaultSharpness);
            const auto error = measure(begin, first, last, bend, limit, previous);
            // One violation rules out this bend and every bend further
            // in that direction. Only a complete scan can improve the fit.
            if (error.peak() <= limit && error.peak() < best.error) {
                best = { error.peak(), bend };
                limit = best.error;
            }
            if ((error.low < -limit && error.high > limit) || std::abs(error.high + error.low) < 1.e-10) {
                break;
            }
            if ((error.high + error.low) * delta > 0.) {
                low = x;
            } else {
                high = x;
            }
        }
        return best;
    }

private:
    Error measure(Iterator begin, const Point* first, const Point* last, const ControlBend& bend,
            double limit, Error& previous) const {
        const double span = last->beat - first->beat;
        const double delta = last->value - first->value;
        Error error;
        const auto check = [&](Witness point) {
            error.include(point, first->value + delta * bend.value(point.time) - point.level);
        };
        // A single known violation is sufficient to discard half the
        // bend range. Recheck the last two extrema before scanning.
        if (previous.high > 0.) {
            check(previous.above);
        }
        if (previous.low < 0.) {
            check(previous.below);
        }
        if (error.peak() > limit) {
            return error;
        }
        const double scale = span / delta;
        for (auto it = begin; it != edges.end() && it->left < last; ++it) {
            const auto* p = it->left;
            const double t = (p->beat - first->beat) / span;
            const double width = (p[1].beat - p->beat) / span;
            if (it == begin || std::prev(it)->left + 1 != p) {
                check({ t, (double) p->value });
            }
            check({ (p[1].beat - first->beat) / span, (double) p[1].value });
            // Inside each straight input edge, error can peak only where
            // the fitted tangent has the same slope as the source.
            if (const auto match = bend.tangentAtSlope(it->slope * scale)) {
                if (match->x > t && match->x < t + width) {
                    const double level = p->value + (match->x - t) * span * it->slope;
                    error.include({ match->x, level }, first->value + delta * match->y - level);
                }
            }
            if (error.low < -limit && error.high > limit) {
                break;
            }
        }
        previous = error;
        return error;
    }

    std::vector<Interval> edges;
};

struct Route {
    size_t count;
    size_t previous;
    ControlBend bend;
    double peak;
};

bool bestRoute(const Run& run, const Point* points, std::vector<Route>& routes, size_t end, double tolerance,
        const std::function<bool()>& cancelled) {
    const auto& previous = routes[end - 1];
    auto& best = routes[end];
    best = { previous.count + 1, end - 1, points[end - 1].bend, previous.peak };
    if (end > 1) {
        const auto direct = run.fit(points, points + end, tolerance);
        if (direct.error <= tolerance) {
            best = { 1, 0, direct.bend, direct.error };
            return true;
        }
    }
    for (size_t i = end - 1; i-- > 1;) {
        if (cancelled && cancelled()) {
            return false;
        }
        const size_t count = routes[i].count + 1;
        if (count > best.count || (count == best.count && routes[i].peak >= best.peak)) {
            continue;
        }
        const double limit = count == best.count ? best.peak : tolerance;
        const auto segment = run.fit(points + i, points + end, limit);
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
    const Run run(points, end);
    const auto direct = run.fit(points, points + end, tolerance);
    if (direct.error <= tolerance) {
        result.back().bend = direct.bend;
        result.push_back(points[end]);
        return true;
    }
    std::vector<Route> routes(end + 1);
    for (size_t j = 1; j <= end; ++j) {
        if ((cancelled && cancelled()) || !bestRoute(run, points, routes, j, tolerance, cancelled)) {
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
        point.bend = route.bend;
    }
    return true;
}

}

Points simplify(const Points& source, double tolerance,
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
        // Keep both ends of shaped edges. Each fitted run has straight input edges.
        if (!(a.bend == ControlBend()) || !a.selected || !b.selected || a.beat == b.beat) {
            pin[i - 1] = pin[i] = true;
        }
        if (a.value != b.value) {
            const bool turn = flatStart == 0 || (a.value - source[flatStart - 1].value) * (b.value - a.value) < 0;
            const bool hold = a.beat - source[flatStart].beat >= 0.25;
            if (turn || hold) {
                pin[flatStart] = pin[i - 1] = true;
            }
            flatStart = i;
        }
    }
    pin[flatStart] = true;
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
