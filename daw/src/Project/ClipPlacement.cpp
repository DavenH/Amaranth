#include "Project/ClipPlacement.h"

namespace Daw {

using namespace juce;

void ClipPlacement::prepare(const ClipSelection& moving, bool duplicate) {
    blocked.clear();
    minimum = -std::numeric_limits<double>::max();
    for (const auto& [id, clip] : moving) {
        const double start = clip["startBeat"];
        const double end = start + (double) clip["lengthBeats"];
        minimum = jmax(minimum, -start);
        if (clip.hasProperty("audioPath")) {
            continue;
        }
        for (auto other : clip.getParent()) {
            if (other.hasType("clip") && laneOf(other) == laneOf(clip)
                    && (duplicate || !moving.count(other["id"]))) {
                const double beat = other["startBeat"];
                blocked.emplace_back(beat - end, beat + (double) other["lengthBeats"] - start);
            }
        }
    }
    std::sort(blocked.begin(), blocked.end(), [](auto a, auto b) { return a.getStart() < b.getStart(); });
    // Open intervals. A shared endpoint is an exact fit between two neighbours.
    size_t count = 0;
    for (auto interval : blocked) {
        if (count && blocked[count - 1].intersects(interval)) {
            blocked[count - 1] = blocked[count - 1].getUnionWith(interval);
        } else {
            blocked[count++] = interval;
        }
    }
    blocked.resize(count);
}

double ClipPlacement::nearest(double delta) const {
    delta = jmax(delta, minimum);
    auto it = std::lower_bound(blocked.begin(), blocked.end(), delta,
            [](auto interval, double value) { return interval.getEnd() <= value; });
    if (it == blocked.end() || delta <= it->getStart()) {
        return delta;
    }
    const double before = it->getStart();
    const double after = it->getEnd();
    return before >= minimum && delta - before <= after - delta ? before : after;
}

}
