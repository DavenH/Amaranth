#pragma once

namespace MorphSliderUpdatePolicy {

// Original drag eligibility. Pan's grid-refresh stage gate is a separate policy.
constexpr bool requestsDetailChange(bool sampleMode, bool panSlider, bool primaryCoordinate) {
    return !sampleMode && (panSlider || !primaryCoordinate);
}

}
