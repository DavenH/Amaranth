#pragma once

#include "Project/Project.h"

namespace Daw {

// The take uses clip-local seconds, just like the editor. Only the final
// splice touches the source points, including those outside a trim.
class AutomationTake {
public:
    using Point = Amaranth::PresetMidiControl;
    using Points = std::vector<Point>;

    void sample(Point point);
    const Points& points() const { return kept; }
    Points splice(const Points& source, double duration) const;
    static int valueAt(const Points& source, double seconds);

private:
    Points kept;
    double minimumSlope = 0.;
    double maximumSlope = 0.;
};

}
