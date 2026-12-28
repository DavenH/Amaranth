#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Policies/Envelope/EnvelopePolicies.h>

#include "EnvelopePointConstraints.h"

namespace EnvelopePointConstraints {

juce::Range<float> phaseLimits(Vertex* vertex, const std::vector<Intercept>& intercepts,
        const Rasterization::EnvelopeMarkerResult& markers, juce::Range<float> base,
        juce::Range<float> inherited, Counts* counts) {
    if (vertex == nullptr || intercepts.empty()) {
        return inherited;
    }
    int owned = -1;
    for (int index = 0; index < int(intercepts.size()); ++index) {
        if (counts != nullptr) {
            ++counts->limitInterceptVisits;
        }
        if (vertex->isOwnedBy(intercepts[std::size_t(index)].cube)) {
            owned = index;
        }
    }
    if (owned >= 0) {
        if (owned == markers.sustainIndex) {
            base.setEnd(1.f);
        }
        if (owned == markers.loopIndex && markers.sustainIndex > 0) {
            base.setEnd(intercepts[std::size_t(markers.sustainIndex)].x - 0.001f);
        }
    }
    return base.getIntersectionWith(inherited);
}

std::vector<VertCube*> slidingLines(VertCube* current, const std::vector<Intercept>& intercepts,
        const Rasterization::EnvelopeMarkerResult& markers, Counts* counts) {
    std::vector<VertCube*> result;
    if (current == nullptr || intercepts.empty() || (markers.sustainIndex < 0 && markers.loopIndex < 0)) {
        return result;
    }
    VertCube* last {};
    bool moving {};
    for (int index = 0; index < int(intercepts.size()); ++index) {
        if (counts != nullptr) {
            ++counts->slidingInterceptVisits;
        }
        auto* cube = intercepts[std::size_t(index)].cube;
        if (moving && cube != nullptr && cube != last) {
            result.push_back(cube);
            last = cube;
        }
        if (cube == current) {
            if (index == markers.sustainIndex || index == markers.loopIndex) {
                moving = true;
            } else {
                break;
            }
        }
    }
    return result;
}

}
