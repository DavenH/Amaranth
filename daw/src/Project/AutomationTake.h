#pragma once

#include "Project/Project.h"

namespace Daw {

// An XY take uses transport seconds until sliced into clip-local takes.
class AutomationTake {
public:
    using Point = Amaranth::PresetMidiControl;
    using Points = std::vector<Point>;
    static constexpr double holdSeconds = 0.18;

    static void sort(Points& points);
    double timestamp(double clock, double elapsed, double block) const;
    void sample(Point point);
    AutomationTake slice(juce::Range<double> seconds) const;
    juce::var edit(Tree clip, const Points& source, double tempo) const;
    const Points& points() const { return kept; }
    Points splice(const Points& source, double duration) const;
    static double interpolatedValueAt(const Points& source, double seconds);
    static int valueAt(const Points& source, double seconds);

private:
    Points kept;
    double minimumSlope = 0.;
    double maximumSlope = 0.;
};

}
