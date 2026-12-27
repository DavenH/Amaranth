#include "CompressorTransfer.h"

namespace Amaranth {

using namespace juce;

Point<float> CompressorTransfer::point(float input, float output) const {
    return {
            bounds.getX() + (input + 60.f) / 60.f * bounds.getWidth(),
            bounds.getBottom() - (output + 60.f) / 60.f * bounds.getHeight()
    };
}

Point<float> CompressorTransfer::knee() const { return point(threshold, threshold + makeup); }
Point<float> CompressorTransfer::end() const { return point(0.f, threshold - threshold / ratio + makeup); }

Path CompressorTransfer::response() const {
    Path path;
    path.startNewSubPath(point(-60.f, -60.f + makeup));
    path.lineTo(knee());
    path.lineTo(end());
    return path;
}

}
