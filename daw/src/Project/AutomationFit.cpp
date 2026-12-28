#include <array>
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

// Use a small, evenly spaced sample of the input to propose elbows.
// Only measure() can certify a fit against the entire piecewise linear run.
struct Samples {
    std::array<Witness, 7> points;

    Samples(const Point* first, const Point* last) {
        const double span = last->beat - first->beat;
        const double delta = last->value - first->value;
        for (size_t i = 0; i < points.size(); ++i) {
            // Stay a quarter of a sample spacing from either endpoint
            // to capture steep attacks and releases.
            const double x = (i + 0.25) / (points.size() - 0.5);
            const double beat = first->beat + span * x;
            const auto* right = std::lower_bound(first + 1, last, beat,
                    [](const Point& p, double time) { return p.beat < time; });
            const auto& left = right[-1];
            const double t = (beat - left.beat) / (right->beat - left.beat);
            points[i] = { x, (left.value - first->value + t * (right->value - left.value)) / delta };
        }
    }

    ControlBend solve(ControlBend::Point seed, double sharpness) const {
        ControlBend bend(seed, sharpness);
        // Gauss-Newton on the two elbow coordinates. Differentiate the
        // editor's own curve so the weight follows the moving elbow.
        for (int pass = 0; pass < 5; ++pass) {
            const auto p = bend.elbow;
            const double dx = p.x < 0.5 ? 1.e-5 : -1.e-5;
            const double dy = p.y < 0.5 ? 1.e-5 : -1.e-5;
            const ControlBend horizontal({ p.x + dx, p.y }, sharpness);
            const ControlBend vertical({ p.x, p.y + dy }, sharpness);
            // Damping keeps the solve stable near the straight diagonal,
            // where moving both coordinates together has no effect.
            constexpr double damping = 1.e-4;
            double xx = damping, xy = 0., yy = damping;
            double rx = 0., ry = 0.;
            for (const auto& [x, level] : points) {
                const double y = bend.value(x);
                const double a = (horizontal.value(x) - y) / dx;
                const double b = (vertical.value(x) - y) / dy;
                xx += a * a;
                xy += a * b;
                yy += b * b;
                rx += a * (level - y);
                ry += b * (level - y);
            }
            const double det = xx * yy - xy * xy;
            const double x = jlimit(0., 1., p.x + (rx * yy - ry * xy) / det);
            const double y = jlimit(0., 1., p.y + (ry * xx - rx * xy) / det);
            bend = ControlBend({ x, y }, sharpness);
            if (bend.elbow.getDistanceSquaredFrom(p) < 1.e-7) {
                break;
            }
        }
        return bend;
    }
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
            // A bend stays above or below the chord. A violation on
            // the straight trial fixes the only possible direction.
            if (step == 0 && error.peak() > limit) {
                const double sign = error.high > limit ? -1. : 1.;
                if ((error.low < -limit && error.high > limit) || !possible(begin, first, last, sign, limit)) {
                    return best;
                }
            }
            // One violation rules out this bend and every bend further
            // in that direction. Only a complete scan can improve the fit.
            if (error.peak() <= limit && error.peak() < best.error) {
                best = { error.peak(), bend };
                limit = best.error;
            }
            if ((error.low < -limit && error.high > limit) || std::abs(error.high + error.low) < 1.e-10) {
                break;
            }
            // Once feasible, sub-millionth elbow precision suffices for
            // route tie-breaking. Keep bisecting for marginal fits.
            if (high - low < 1.e-6 && best.error <= limit) {
                break;
            }
            if ((error.high + error.low) * delta > 0.) {
                low = x;
            } else {
                high = x;
            }
        }
        if (best.error <= limit) {
            return best;
        }
        // Only pay for a two-axis fit when it can rescue a rejected segment.
        const double seed = (low + high) * 0.5;
        const Samples samples(first, last);
        for (double sharpness : { ControlBend::defaultSharpness, 0., 0.4, 0.7, 1. }) {
            const auto bend = samples.solve({ seed, 1. - seed }, sharpness);
            const auto error = measure(begin, first, last, bend, limit, previous);
            if (error.peak() <= limit) {
                best = { error.peak(), bend };
                limit = best.error;
            }
        }
        return best;
    }

private:
    // The gap between a bend and its chord is concave. Moving right,
    // gap / x cannot increase and gap / (1 - x) cannot decrease.
    // Track the bounds allowed by the tolerance at each previous knot.
    bool possible(Iterator begin, const Point* first, const Point* last, double sign, double limit) const {
        const double span = last->beat - first->beat;
        const double delta = last->value - first->value;
        double left = std::numeric_limits<double>::infinity();
        double right = 0.;
        for (auto it = begin; it != edges.end() && it->left < last; ++it) {
            for (const auto* p : { it->left, it->left + 1 }) {
                if (p == first || p == last) {
                    continue;
                }
                const double x = (p->beat - first->beat) / span;
                const double gap = sign * (p->value - first->value - x * delta);
                if (gap - limit > left * x || gap + limit < right * (1. - x)) {
                    return false;
                }
                left = jmin(left, (gap + limit) / x);
                right = jmax(right, (gap - limit) / (1. - x));
            }
        }
        return true;
    }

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
