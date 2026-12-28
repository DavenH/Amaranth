#pragma once

#include <array>
#include <functional>

#include "ViewportPresentation.h"

namespace GuideCurveBackgroundPresentation {

struct View {
    float padding {};
    float noise {};
    float dcOffset {};
    float phase {};
};

// Margins and unsmoothed boundary lines are pixels. Bands retain world coordinates
// for the original renderer's float projection, after its integer margin projection.
struct Frame {
    std::array<ViewportPresentation::Fill, 2> margins;
    std::array<ViewportPresentation::Line, 2> boundaries;
    std::array<ViewportPresentation::Fill, 3> bands;
};

Frame frame(int width, int height, const View& view, const std::function<int(float)>& scaleX);

}
