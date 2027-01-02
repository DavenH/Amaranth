#include "Automation/ControlBend.h"

#include <cmath>

namespace Amaranth {

ControlBend::ControlBend(Point corner, double amount) :
        elbow       (corner)
    ,   sharpness   (amount) {
    const auto offset = corner - Point(0.5, 0.5);
    const double radius = std::sqrt(2. * offset.getDistanceSquaredFromOrigin());
    weight = juce::jmin(maximumWeight, 1. + 6. * amount * radius * radius / (1.15 - radius));
}

bool ControlBend::operator==(const ControlBend& other) const {
    return elbow == other.elbow && sharpness == other.sharpness && weight == other.weight;
}

ControlBend ControlBend::moved(Point delta) const {
    if (delta.isOrigin()) {
        return *this;
    }
    auto p = elbow + delta;
    // Intersect the free leg with the box, keeping its direction.
    const double low = juce::jmin(p.x, p.y);
    if (low < 0.) {
        p.x = juce::jlimit(0., 1., (p.x - low) / (1. - low));
        p.y = juce::jlimit(0., 1., (p.y - low) / (1. - low));
    } else {
        p /= juce::jmax(1., p.x, p.y);
    }
    return adjusted(p, sharpness);
}

ControlBend ControlBend::withSharpness(double amount) const {
    return adjusted(elbow, juce::jlimit(0., 1., amount));
}

ControlBend ControlBend::adjusted(Point corner, double amount) const {
    // Preserve the weight adjustment of a subdivided curve as a drag starts.
    ControlBend result(corner, amount);
    const double adjustment = weight - ControlBend(elbow, sharpness).weight;
    result.weight = juce::jlimit(1., maximumWeight, result.weight + adjustment);
    return result;
}

ControlBend::Point ControlBend::at(double t) const {
    const double a = (1. - t) * (1. - t);
    const double b = 2. * weight * t * (1. - t);
    const double c = t * t;
    return (elbow * b + Point(c, c)) / (a + b + c);
}

ControlBend::Point ControlBend::grip() const {
    const double p = (elbow.x + elbow.y) * 0.5;
    const double root = std::sqrt(p);
    return at(root / (root + std::sqrt(1. - p)));
}

std::optional<ControlBend::Point> ControlBend::tangentAtSlope(double slope) const {
    // dy/dt - slope * dx/dt has a quadratic numerator in u = t/(1-t).
    // Opposite signs at the endpoints give a unique positive root.
    const double a = weight * ((1. - elbow.y) - slope * (1. - elbow.x));
    const double b = 1. - slope;
    const double c = weight * (elbow.y - slope * elbow.x);
    if (a * c >= 0.) {
        return {};
    }
    const double root = std::sqrt(b * b - 4. * a * c);
    const double u = a * b >= 0. ? -2. * c / (b + std::copysign(root, a))
                                : (std::copysign(root, a) - b) / (2. * a);
    return at(u / (1. + u));
}

// Solve x(t) in t/(1-t), choosing the root form that avoids cancellation.
double ControlBend::parameter(double x) const {
    if (x <= 0. || x >= 1.) {
        return x;
    }
    const double h = weight * (elbow.x - x);
    const double root = std::sqrt(h * h + x * (1. - x));
    return h >= 0. ? x / (x + root + h) : (root - h) / (1. - x + root - h);
}

double ControlBend::value(double x) const {
    return straight() ? x : at(parameter(x)).y;
}

ControlBend ControlBend::retained(double from, double to) const {
    if (straight()) {
        return *this;
    }
    // Homogeneous de Casteljau subdivision. Renormalise both endpoint weights
    // to one and express the middle control in the retained bounding box.
    const double u = parameter(from);
    const double v = parameter(to);
    const auto denominator = [&](double t) { return 1. + 2. * (weight - 1.) * t * (1. - t); };
    const double b = weight * (u * (1. - v) + v * (1. - u));
    const double c = u * v;
    const double d = (1. - u) * (1. - v) + b + c;
    const auto middle = (elbow * b + Point(c, c)) / d;
    const auto start = at(u);
    const auto end = at(v);
    const auto local = [](double a, double m, double z) {
        return z > a ? juce::jlimit(0., 1., (m - a) / (z - a)) : 0.5;
    };
    ControlBend result;
    result.elbow = { local(start.x, middle.x, end.x), local(start.y, middle.y, end.y) };
    result.weight = juce::jlimit(1., weight, d / std::sqrt(denominator(u) * denominator(v)));
    result.sharpness = sharpness;
    return result;
}

}
