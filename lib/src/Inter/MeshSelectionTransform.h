#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "PanelState.h"
#include "SelectionTransform.h"
#include "../Curve/Mesh/VertexValueBatch.h"

class CollisionDetector;

namespace MeshSelectionTransform {

struct Counts {
    std::size_t frameVisits {};
    std::size_t phaseQueries {};
    std::size_t collisionChecks {};
    std::size_t rollbackFrameVisits {};
};

struct Context {
    const Dimensions& dimensions;
    std::vector<VertexFrame>& frames;
    CollisionDetector& collision;
    // Quiet limit query after the original proposed model coordinates are written.
    std::function<juce::Range<float>(Vertex*, const Vertex2&)> phaseLimits;
    juce::Range<float> xLimits;
    juce::Range<float> yLimits;
    bool checkCollisions {};
};

struct Result {
    bool valid {};
    bool prepareLocal {};
    bool loweredDetail {};
    bool collisionRejected {};
    // Already applied, including ordered aliases and last-valid collision rollback.
    // A failed operation restores its prefix before returning valid=false.
    VertexValueBatch packet;
    Counts work;
};

Result apply(Context& context, const SelectionTransform::Frame& transform);

}
