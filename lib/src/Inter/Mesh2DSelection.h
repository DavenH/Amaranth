#pragma once

#include <functional>
#include <optional>
#include <unordered_set>
#include <vector>

#include "MeshSelectionGeometry.h"
#include "PanelState.h"
#include "SelectionTransform.h"
#include "../Curve/Mesh/DepthVert.h"

class MorphPositioner;

// Original prepared 2D hit and hidden-morph viewable-point rules. These quiet
// operations borrow the caller's admitted storage; they own no toolkit lifecycle.
namespace Mesh2DSelection {

// Borrowed frame outputs preserve original expansion order and aliases.
struct MovingFrames {
    std::vector<VertexFrame>& xy;
    std::vector<VertexFrame>& horizontal;
    std::vector<VertexFrame>& all;
};

// Existing hosts may override linked expansion; this query must remain quiet.
using TargetExpansion = std::function<juce::Array<Vertex*>(VertCube*, Vertex*)>;

struct Current {
    Vertex* vertex {};
    VertCube* cube {};
    int interceptIndex {};
    int freeIndex {};
    int curveIndex {};
};

// Optional literal storage admission. Cube admission covers its corner reads;
// vertex admission covers cached/free pointers and the final selected target.
struct Admission {
    std::function<bool(VertCube*)> cube;
    std::function<bool(Vertex*)> vertex;
};

struct Query {
    const std::vector<Vertex*>& vertices;
    const std::vector<Intercept>& intercepts;
    const std::vector<DepthVert>& viewable;
    const Dimensions& dimensions;
    const MorphPosition& morph;
    MeshSelectionGeometry::Viewport viewport;
    int padding {};
    Admission admission;
};

struct Result {
    Current current;
    // Preserve C1's raw nearest-index comparison after its corner lookup,
    // including when a free point replaces that nearest intercept.
    bool changed {};
};

struct DepthRange {
    int dimension {};
    float base {};
    float depth {};
};

void appendFrames(const juce::Array<Vertex*>& targets, std::vector<VertexFrame>& destination,
                  const Dimensions& dimensions);
void prepareMovingFrames(MovingFrames destination, VertCube* currentCube, Vertex* currentVertex,
                         const std::vector<VertCube*>& slidingLines, const Dimensions& dimensions,
                         const MorphPosition& interactionMorph, const TargetExpansion& expand);
// Stable retirement of only detached identities; surviving selection retains
// its order without dereferencing any vertex.
void retireSelected(std::vector<Vertex*>& selected, const std::unordered_set<Vertex*>& detached);

// Surviving frames retain their ordering, origins and last-valid coordinates.
void retireFrames(std::vector<VertexFrame>& frames, const std::unordered_set<Vertex*>& detached);

Result locate(const Query& query, const Vertex2& pointer, const Current& previous);

// Hidden 2D marquee selection follows intercept order, including repeated owners.
std::vector<MeshSelectionGeometry::VertexMatch> interceptsInBox(
        const std::vector<Intercept>& intercepts, const MorphPosition& interactionMorph,
        const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box,
        const std::function<int(Vertex*)>& indexOf = {}, const Admission& admission = {});

// Viewable ownerless vertices use the raw morph box, independently of Scratch.
std::vector<DepthRange> captureDepthRanges(const Dimensions& dimensions, MorphPositioner& positioner);
void prepareViewable(std::vector<DepthVert>& destination, const std::vector<Vertex*>& vertices,
                     const Dimensions& dimensions, const std::vector<DepthRange>& ranges);
void prepareSelectedFrames(std::vector<VertexFrame>& destination, const std::vector<Vertex*>& selected,
                           const Dimensions& dimensions, const MorphPosition& ownerMorph,
                           const MeshSelectionGeometry::Links& links, bool envelope,
                           VertCube::ReductionData& reduction);

// Logical points own pivot extrema and ordered centre sums.
// Envelope Time-pole corners contribute to bounds but not to the centre.
SelectionTransform::Pivots selectionPivots(const std::vector<Vertex*>& selected,
        const Dimensions& dimensions, const MorphPosition& ownerMorph, bool wrapsPhase,
        bool envelope, VertCube::ReductionData& reduction);

// Interaction corner queries use the original adjusted morph. The caller omits
// this operation for getModPosition(adjust=false), returning the raw morph instead.
MorphPosition interactionMorph(MorphPositioner& positioner, bool ignoreTime, bool scratchesTime,
                              std::optional<int> scratchChannel);

}
