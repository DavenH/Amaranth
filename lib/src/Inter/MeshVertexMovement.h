#pragma once

#include <cstddef>
#include <functional>

#include "Mesh2DSelection.h"
#include "PointListInteraction.h"
#include "../Curve/Mesh/VertexValueBatch.h"

class CollisionDetector;
class Mesh;

namespace MeshVertexMovement {

struct Counts {
    std::size_t frameVisits {};
    std::size_t collisionSetups {};
    std::size_t collisionChecks {};
    std::size_t refinementSteps {};
    std::size_t phaseCubeVisits {};
};

struct Context {
    Mesh& mesh;
    const Dimensions& dimensions;
    Mesh2DSelection::MovingFrames frames;
    CollisionDetector& collision;
    const MorphPosition& ownerMorph;
    VertCube::ReductionData& reduction;
    // Pure, synchronous limit query; no mutation, preparation or publication.
    std::function<juce::Range<float>(Vertex*)> phaseLimits;
    juce::Range<float> currentPhaseLimits;
    juce::Range<float> yLimits;
    bool dimensionCheck {};
    bool is3D {};
    bool wrapsPhase {};
    bool checkCollisions {};
    bool envelope {};
};

struct Result {
    bool valid {};
    bool prepareLocal {};
    // Quiet writes are already applied. Retain ordered aliases/refinement/wrap
    // transitions so the caller can roll back until its history adopts them.
    VertexValueBatch packet;
    Counts work;
};

Result apply(Context& context, const PointListInteraction::Motion& motion);
VertexValueBatch normalizeLinePhases(Mesh& mesh, bool wraps, std::size_t* cubeVisits = nullptr);

}
