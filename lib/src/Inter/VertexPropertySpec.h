#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "../Curve/Mesh/Vertex.h"

// Shared authoring context facts; the public shapes retain Interactor::VertexProps.
struct VertexPropertySpec {
    struct SelectionFacts {
        SelectionFacts();

        std::array<int, Vertex::numElements> guideChannels;
        bool curveUsesGuideGain {};
    };

    VertexPropertySpec();
    static VertexPropertySpec componentMesh();
    static VertexPropertySpec pointList();
    static VertexPropertySpec envelope();
    static SelectionFacts inspectSelection(const std::vector<Vertex*>& selected,
                                          bool hiddenDimensions, std::size_t closestCubeCount);
    static bool curveUsesGuideGain(std::size_t closestCubeCount, bool componentGuideIsNull);

    juce::StringArray dimensionNames;
    bool sliderApplicable[Vertex::numElements] {};
    bool guideCurveApplicable[Vertex::numElements] {};
    bool ampVsPhaseApplicable {};
    bool isEnvelope {};
};
