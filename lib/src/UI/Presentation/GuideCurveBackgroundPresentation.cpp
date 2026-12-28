#include "GuideCurveBackgroundPresentation.h"

namespace GuideCurveBackgroundPresentation {

Frame frame(int width, int height, const View& view, const std::function<int(float)>& scaleX) {
    const int innerLeft = scaleX(view.padding);
    const int innerRight = scaleX(1.f - view.padding);
    const Color margin(0.085f, 0.085f, 0.085f, 1.f);
    const Color boundary(0.2f, 0.2f, 0.2f, 0.5f);
    const float right = 1.f - view.padding;
    const float size = 1.f - 2.f * view.padding;
    Frame result;
    result.margins = {{
        { 0.f, float(height), float(innerLeft), 0.f, margin },
        { float(width), float(height), float(innerRight), 0.f, margin }
    }};
    result.boundaries = {{
        { float(innerLeft), float(height), float(innerLeft), 0.f, boundary },
        { float(innerRight), float(height), float(innerRight), 0.f, boundary }
    }};
    result.bands = {{
        { view.padding, 0.5f + 0.5f * view.noise, right, 0.5f - 0.5f * view.noise,
          Color(0.7f, 0.55f, 0.18f, 0.17f) },
        { view.padding, 0.5f + 0.5f * view.dcOffset, right, 0.5f - 0.5f * view.dcOffset,
          Color(0.7f, 0.08f, 0.5f, 0.17f) },
        { 0.5f - 0.5f * size * view.phase, 0.f, 0.5f + 0.5f * size * view.phase, 1.f,
          Color(0.3f, 0.6f, 0.9f, 0.17f) }
    }};
    return result;
}

}
