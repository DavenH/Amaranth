#pragma once

#include <climits>

namespace PanelSplitGeometry {

struct Constraints {
    const int minFirst = 0;
    const int maxFirst = INT_MAX;
    const int minSecond = 0;
    const int maxSecond = INT_MAX;
};

struct AxisSizes {
    const int first;
    const int second;
};

// Signed dimensions preserve PanelPair's results even when its minimums cannot fit.
struct Rect {
    const int x;
    const int y;
    const int width;
    const int height;
};

struct Layout {
    const Rect first;
    const Rect second;
    const Rect dragger;
};

// Round each child independently, then apply minFirst else minSecond, then maxFirst else maxSecond.
// Do not normalize the portion, negative dimensions, or a one-pixel discrepancy in the total.
[[nodiscard]] AxisSizes splitAxis(
        int length,
        float portion,
        int border,
        const Constraints& constraints = {}) noexcept;

[[nodiscard]] Layout splitBounds(
        const Rect& bounds,
        bool sideBySide,
        float portion,
        int border,
        const Constraints& constraints = {}) noexcept;

}
