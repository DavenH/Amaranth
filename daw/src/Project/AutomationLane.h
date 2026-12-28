#pragma once

#include "Project/AutomationTake.h"

namespace Daw {

// A track-time view of one controller. Clip events retain local times so a
// write can splice into trimmed patterns without losing offscreen points.
class AutomationLane {
public:
    struct Region {
        Tree clip;
        juce::Range<double> seconds;
        AutomationTake::Points points;
        double held = 0.;
    };

    void bind(Tree track, int controller);
    struct Reading {
        double value;
        double nextStart;
    };
    Reading read(double seconds) const;
    int valueAt(double seconds) const;
    void appendEdits(juce::Array<juce::var>& commands, const AutomationTake& take) const;
    const std::vector<Region>& regions() const { return clips; }

private:
    std::vector<Region> clips;
    juce::String trackId;
    int cc = 1;
    double tempo = 120.;
};

}
