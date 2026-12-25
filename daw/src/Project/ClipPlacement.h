#pragma once

#include "Project/Project.h"

namespace Daw {

using ClipSelection = std::map<juce::String, Tree>;

class ClipPlacement {
public:
    void prepare(const ClipSelection& moving, bool duplicate = false);
    double nearest(double delta) const;

private:
    double minimum = 0.;
    std::vector<juce::Range<double>> blocked;
};

}
