#pragma once

#include <array>

#include "Dimensions.h"
#include "../Curve/Mesh/VertCube.h"
#include "../Curve/Mesh/Intercept.h"
#include "../Curve/Mesh/Vertex2.h"
#include "../Obj/MorphPosition.h"
#include "../UI/Presentation/ViewportGeometry.h"

namespace MeshSelectionGeometry {

struct Links {
    bool time {};
    bool red {};
    bool blue {};
};

struct Viewport {
    ViewportGeometry::Bounds bounds;
    ZoomRect zoom;
    // Original selection normalizes by the input surface, which can differ from projected bounds.
    int normalizationWidth;
    int normalizationHeight;
};

struct VertexMatch {
    Vertex* vertex {};
    int index { -1 };
};

struct PointHit {
    Vertex* vertex {};
    int vertexIndex { -1 };
    int interceptIndex { -1 };
};

struct CurveHit {
    bool inspected {};
    int waveSegment { -1 };
    bool within() const { return waveSegment >= 0; }
};

struct SelectionBox {
    juce::Rectangle<int> bounds { -10, -10, 0, 0 };
    std::array<Vertex2, 4> corners;
    bool active {};
    bool valid { true };
};

struct SelectionHandle {
    int edge { -1 };
    bool inside {};
    bool highlighted() const { return edge >= 0 || inside; }
};

// Original nearest-in-X intercept and first matching durable phase, in storage order.
int closestInterceptIndex(const std::vector<Intercept>& intercepts, float x, int padding = 0);
VertexMatch matchPhase(const std::vector<Vertex*>& vertices, int dimension, float x, Vertex* previous = nullptr);
PointHit pointListHit(const std::vector<Vertex*>& vertices, const std::vector<Intercept>& intercepts,
                      float x, int dimension, Vertex* previous = nullptr);
VertexMatch closestVertex(const std::vector<Vertex*>& vertices, const Dimensions& dims,
                          const MorphPosition& morph, const Vertex2& pointer);
juce::Range<float> adjacentPhaseLimits(const Vertex* vertex, const std::vector<Intercept>& intercepts,
                                     int dimension, float maximum, juce::Range<float> fallback);
juce::Range<float> adjacentPhaseLimitsAt(const Vertex* vertex, const std::vector<Intercept>& intercepts,
                                       float lookupPhase, float maximum, juce::Range<float> fallback);
bool vertexHit(const Vertex2& world, const Vertex2& local, const Viewport& viewport);
CurveHit curveProximity(Buffer<float> waveX, Buffer<float> waveY, const Vertex2& pointer,
                        const Viewport& viewport, bool inSelection, float threshold = 7.f);
SelectionBox selectionBox(const std::vector<Vertex*>& selected, const Dimensions& dims,
                          bool wrapsPhase, const Viewport& viewport);
SelectionBox selectionBox(Buffer<const float> x, Buffer<const float> y, const Viewport& viewport);
std::vector<VertexMatch> pointsInBox(const std::vector<Vertex*>& vertices, const Dimensions& dims,
                                    const Viewport& viewport, juce::Rectangle<int> box);
void constrainSelectionCorners(Vertex2* corners, std::size_t count, int width, int height);
SelectionHandle selectionHandle(const Vertex2* corners, std::size_t count,
                                juce::Rectangle<int> bounds, juce::Point<int> pointer);

// Preserve topology order and aliases; only null entries are removed after expansion.
juce::Array<Vertex*> linkedTargets(const VertCube* cube, Vertex* start, const Dimensions& dims, const Links& links);

// Requires populated cube corners. Visible query coordinates are updated in place,
// except y=Amp: an explicit nonnegative Amp still participates without taking pointer.y.
Vertex* closestCorner(
        const VertCube& cube,
        const Dimensions& dims,
        const Vertex2& pointer,
        Vertex& query,
        const Viewport& viewport);
// Starts Phase/Amp at -1 before applying visible coordinates, as in the original morph overload.
Vertex* closestCorner(
        const VertCube& cube,
        const Dimensions& dims,
        const Vertex2& pointer,
        const MorphPosition& morph,
        const Viewport& viewport);

// Reuse the caller's reduction workspace and mature intercept/centroid calculations.
VertCube* closestOwner(
        const Vertex& vertex,
        const MorphPosition& morph,
        bool envelope,
        VertCube::ReductionData& reduction);

}
