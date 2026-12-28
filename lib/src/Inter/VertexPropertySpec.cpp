#include "VertexPropertySpec.h"

#include "../Curve/Mesh/VertCube.h"

VertexPropertySpec::SelectionFacts::SelectionFacts() {
    guideChannels.fill(-1);
}

VertexPropertySpec::VertexPropertySpec() :
        dimensionNames { "Time", "Phase", "Amp", "Red", "Blue", "Curve" } {
    for (auto& applicable : sliderApplicable) {
        applicable = true;
    }
    for (auto& applicable : guideCurveApplicable) {
        applicable = true;
    }
}

VertexPropertySpec VertexPropertySpec::componentMesh() {
    VertexPropertySpec spec;
    spec.ampVsPhaseApplicable = true;
    return spec;
}

VertexPropertySpec VertexPropertySpec::pointList() {
    VertexPropertySpec spec;
    for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        spec.sliderApplicable[dimension] = false;
        spec.dimensionNames.set(dimension, {});
    }
    for (auto& applicable : spec.guideCurveApplicable) {
        applicable = false;
    }
    spec.dimensionNames.set(Vertex::Phase, "x");
    spec.dimensionNames.set(Vertex::Amp, "y");
    return spec;
}

VertexPropertySpec VertexPropertySpec::envelope() {
    auto spec = componentMesh();
    spec.sliderApplicable[Vertex::Time] = false;
    spec.dimensionNames.set(Vertex::Phase, "Time");
    spec.dimensionNames.set(Vertex::Time, {});
    spec.isEnvelope = true;
    return spec;
}

VertexPropertySpec::SelectionFacts VertexPropertySpec::inspectSelection(
        const std::vector<Vertex*>& selected, bool hiddenDimensions, std::size_t closestCubeCount) {
    SelectionFacts facts;
    if (hiddenDimensions && !selected.empty() && selected.front() != nullptr
            && !selected.front()->owners.isEmpty()) {
        if (auto* cube = selected.front()->owners.getFirst()) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                facts.guideChannels[static_cast<std::size_t>(dimension)] = cube->guideCurveAt(dimension);
            }
        }
    }
    facts.curveUsesGuideGain = curveUsesGuideGain(closestCubeCount, facts.guideChannels[Vertex::Time] < 0);
    return facts;
}

bool VertexPropertySpec::curveUsesGuideGain(std::size_t closestCubeCount, bool componentGuideIsNull) {
    return closestCubeCount == 1 && !componentGuideIsNull;
}
