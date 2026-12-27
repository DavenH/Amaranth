#pragma once

#include <set>

#include "Project/Project.h"

namespace Daw::AutomationFit {

struct Point {
    double beat;
    int value;
    double curve;
    int event;
    bool selected;
    double skew {};
    Amaranth::ControlBend bend;
};

using Points = std::vector<Point>;

// Only the chosen source window enters the fit. Original array indices survive sorting.
Points window(const juce::var& events, const std::set<int>& selected);
Points simplify(const Points& source, double tolerance,
        const std::function<bool()>& cancelled = {});
juce::var replace(const juce::var& events, const Points& source, const Points& fit);

}
