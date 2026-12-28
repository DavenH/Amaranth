#pragma once

#include <cstddef>
#include <vector>

#include "Mesh2DSelection.h"
#include "../Curve/Mesh/VertexValueBatch.h"

namespace PencilInteraction {

struct HiddenEditContext {
    const std::vector<Intercept>& intercepts;
    const Dimensions& dimensions;
    const std::vector<Vertex2>& path;
    MorphPosition interactionMorph;
    Vertex2 pointer;
    MeshSelectionGeometry::Viewport viewport;
    juce::Range<float> yLimits;
    Mesh2DSelection::TargetExpansion expand;
};

struct HiddenEditCounts {
    std::size_t interceptVisits {};
    std::size_t interpolatedPoints {};
    std::size_t cornerQueries {};
    std::size_t targetVisits {};
    std::size_t writes {};
};

struct HiddenEditResult {
    bool valid {};
    bool touched {};
    VertexValueBatch packet;
    HiddenEditCounts work;
};

// The packet is already applied and retains sequential aliases. The host owns
// source admission, history adoption and preparation; failure restores all writes.
HiddenEditResult hiddenEdit(const HiddenEditContext& context);

}
