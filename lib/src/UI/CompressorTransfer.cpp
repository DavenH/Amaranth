#include "CompressorTransfer.h"

namespace Amaranth {

using namespace juce;

CompressorTransfer::CompressorTransfer(Rectangle<float> area, float threshold, float ratio,
        float makeupDb, float width, ControlBend bend) :
        bounds(area)
    ,   makeup(makeupDb) {
    curve.configure(threshold, ratio, width, bend);
}

Point<float> CompressorTransfer::point(float input, float output) const {
    return {
            bounds.getX() + (input + 60.f) / 60.f * bounds.getWidth(),
            bounds.getBottom() - (output + 60.f) / 60.f * bounds.getHeight()
    };
}

Point<float> CompressorTransfer::responseAt(float input) const {
    return point(input, input + makeup - curve.reduction(input));
}

Point<float> CompressorTransfer::knee() const { return responseAt(curve.threshold()); }
Point<float> CompressorTransfer::end() const { return responseAt(0); }

Path CompressorTransfer::response() const {
    Path path;
    path.startNewSubPath(responseAt(-60));
    if (curve.width() == 0 && curve.bend().straight()) {
        path.lineTo(knee());
    } else {
        const int steps = jmax(1, roundToInt(bounds.getWidth()));
        for (int i = 1; i < steps; ++i) {
            path.lineTo(responseAt(-60.f + 60.f * i / steps));
        }
    }
    path.lineTo(end());
    return path;
}

}
