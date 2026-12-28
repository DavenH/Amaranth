#include <cmath>

#include "OscillatorLayerParameterPresentation.h"

namespace OscillatorLayerParameterPresentation {

Spec pan() {
    return { "pan", "Layer pan", {}, {} };
}

Spec range(bool magnitude) {
    StringFunction value = magnitude
            ? StringFunction().mul(12.f).sub(-4.f).powRev(2.f).abs().log().mul(6.f / logf(2.f))
            : StringFunction().mul(5.f).pow(M_E);
    return { magnitude ? "range" : "width", "Layer dynamic range", value,
             value.withPostString(magnitude ? " dB" : juce::String(L" \u03c0")) };
}

}
