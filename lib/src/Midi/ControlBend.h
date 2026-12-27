#pragma once

#include <optional>

#include <JuceHeader.h>

namespace Amaranth {

// Rational quadratic with fixed endpoints (0,0) and (1,1).
struct ControlBend {
    static constexpr double maximumWeight = 41.;
    static constexpr double defaultSharpness = 0.12;
    using Point = juce::Point<double>;

    ControlBend() = default;
    ControlBend(Point elbow, double sharpness);

    bool operator==(const ControlBend& other) const;
    bool straight() const { return elbow.x == elbow.y; }
    ControlBend moved(Point delta) const;
    ControlBend withSharpness(double amount) const;
    ControlBend retained(double from, double to) const;
    Point grip() const;
    std::optional<Point> tangentAtSlope(double slope) const;
    Point at(double t) const;
    double value(double x) const;

    Point elbow { 0.5, 0.5 };
    double sharpness = defaultSharpness;
    double weight = 1.;

private:
    ControlBend adjusted(Point corner, double amount) const;
    double parameter(double x) const;
};

}
