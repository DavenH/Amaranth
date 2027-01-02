#pragma once

#include <algorithm>
#include <array>

namespace Amaranth {

// Bipolar pan attenuates the opposite side without boosting the favoured side.
inline std::array<float, 2> stereoGain(float gain, float pan) {
    return { gain * std::min(1.f, 1.f - pan), gain * std::min(1.f, 1.f + pan) };
}

}
