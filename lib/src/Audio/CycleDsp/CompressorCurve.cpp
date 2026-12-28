#include "CompressorCurve.h"

namespace CycleDsp {

void CompressorCurve::configure(float threshold, float ratio, float width, Amaranth::ControlBend bend) {
    thresholdDb = threshold;
    ratioValue = ratio;
    widthDb = width;

    // Both legs of the rational quadratic must have slope in [0, 1]
    // after ratio scaling. This also keeps 1:1 exactly transparent.
    const double x = bend.elbow.x;
    const double y = ratio == 1.f ? x : juce::jlimit(1. - ratio * (1. - x), ratio * x, bend.elbow.y);
    if (y != bend.elbow.y) {
        bend = Amaranth::ControlBend({ x, y }, bend.sharpness);
    }
    if (shape == bend) {
        return;
    }
    shape = bend;
    if (!shape.straight()) {
        for (int i = 0; i <= intervals; ++i) {
            compressed[i] = (float) shape.value((double) i / intervals);
        }
    }
}

float CompressorCurve::reduction(float inputDb) const {
    const float distance = inputDb - thresholdDb;
    const float half = 0.5f * widthDb;
    if (distance <= -half || ratioValue == 1.f) {
        return 0;
    }
    const float offset = distance + half;
    const float over = distance >= half ? distance : offset * offset / (2 * widthDb);
    const float span = -thresholdDb;
    if (shape.straight() || over >= span) {
        return over * (1 - 1 / ratioValue);
    }

    const float index = over / span * intervals;
    const int i = juce::jmin(intervals - 1, (int) index);
    const float output = juce::jmap(index - i, compressed[i], compressed[i + 1]);
    return juce::jmax(0.f, over - span * output / ratioValue);
}

}
