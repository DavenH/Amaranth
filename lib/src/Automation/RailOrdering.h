#pragma once

#include <algorithm>

namespace Amaranth::ControlCurve {

// Each rail must be monotone within the supplied interval. Subdivide only
// where the ranges overlap. Reverb uses nine levels between adjacent keys.
template<class Lower, class Upper>
bool ordered(float start, float end, const Lower& lower, const Upper& upper, int depth = 9) {
    const float x = lower(start);
    const float y = upper(start);
    const float u = lower(end);
    const float v = upper(end);
    if (x >= y || u >= v) {
        return false;
    }
    if (depth == 0 || std::max(x, u) < std::min(y, v)) {
        return true;
    }
    const float mid = (start + end) * 0.5f;
    return ordered(start, mid, lower, upper, depth - 1) && ordered(mid, end, lower, upper, depth - 1);
}

}
