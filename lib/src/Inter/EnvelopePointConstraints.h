#pragma once

#include <cstddef>
#include <vector>

#include "JuceHeader.h"

class Vertex;
class VertCube;
struct Intercept;

namespace Rasterization {
    struct EnvelopeMarkerResult;
}

// Original Envelope point limits and following release-line selection. Callers
// provide one coherent prepared view and retain storage/input ownership.
namespace EnvelopePointConstraints {

struct Counts {
    std::size_t limitInterceptVisits {};
    std::size_t slidingInterceptVisits {};
};

juce::Range<float> phaseLimits(Vertex* vertex, const std::vector<Intercept>& intercepts,
        const Rasterization::EnvelopeMarkerResult& markers, juce::Range<float> base,
        juce::Range<float> inherited, Counts* counts = nullptr);
std::vector<VertCube*> slidingLines(VertCube* current, const std::vector<Intercept>& intercepts,
        const Rasterization::EnvelopeMarkerResult& markers, Counts* counts = nullptr);

}
