#include <algorithm>
#include <cmath>
#include <iterator>

#include "Mesh2DSelection.h"
#include "MorphPositioner.h"
#include "../Util/CommonEnums.h"
#include "../Util/NumberUtils.h"

namespace Mesh2DSelection {

std::vector<MeshSelectionGeometry::VertexMatch> interceptsInBox(
        const std::vector<Intercept>& intercepts, const MorphPosition& interactionMorph,
        const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box,
        const std::function<int(Vertex*)>& indexOf, const Admission& admission) {
    std::vector<MeshSelectionGeometry::VertexMatch> result;
    for (const auto& intercept : intercepts) {
        const int x = juce::roundToInt(ViewportGeometry::scaleX(intercept.x, viewport.bounds, viewport.zoom));
        const int y = juce::roundToInt(ViewportGeometry::scaleY(intercept.y, viewport.bounds, viewport.zoom));
        if (box.contains(x, y) && intercept.cube != nullptr
                && (!admission.cube || admission.cube(intercept.cube))) {
            auto* vertex = intercept.cube->findClosestVertex(interactionMorph);
            if (!admission.vertex || admission.vertex(vertex)) {
                result.push_back({ vertex, indexOf ? indexOf(vertex) : -1 });
            }
        }
    }
    return result;
}

void appendFrames(const juce::Array<Vertex*>& targets, std::vector<VertexFrame>& destination,
                  const Dimensions& dimensions) {
    for (auto* vertex : targets) {
        if (vertex == nullptr) {
            jassertfalse;
            continue;
        }
        destination.emplace_back(vertex, Vertex2(vertex->values[dimensions.x], vertex->values[dimensions.y]));
    }
}

void prepareMovingFrames(MovingFrames destination, VertCube* currentCube, Vertex* currentVertex,
                         const std::vector<VertCube*>& slidingLines, const Dimensions& dimensions,
                         const MorphPosition& interactionMorph, const TargetExpansion& expand) {
    destination.horizontal.clear();
    destination.xy.clear();
    destination.all.clear();
    for (auto* cube : slidingLines) {
        appendFrames(expand(cube, cube->findClosestVertex(interactionMorph)), destination.horizontal, dimensions);
    }
    appendFrames(expand(currentCube, currentVertex), destination.xy, dimensions);
    std::copy(destination.xy.begin(), destination.xy.end(), std::back_inserter(destination.all));
    std::copy(destination.horizontal.begin(), destination.horizontal.end(), std::back_inserter(destination.all));
}

void retireSelected(std::vector<Vertex*>& selected, const std::unordered_set<Vertex*>& detached) {
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](Vertex* vertex) {
        return detached.count(vertex) != 0;
    }), selected.end());
}

void retireFrames(std::vector<VertexFrame>& frames, const std::unordered_set<Vertex*>& detached) {
    frames.erase(std::remove_if(frames.begin(), frames.end(), [&](const VertexFrame& frame) {
        return detached.count(frame.vert) != 0;
    }), frames.end());
}

Result locate(const Query& query, const Vertex2& pointer, const Current& previous) {
    Result result { previous };
    const auto vertexAdmitted = [&](Vertex* vertex) {
        return vertex == nullptr || !query.admission.vertex || query.admission.vertex(vertex);
    };
    const auto cubeAdmitted = [&](VertCube* cube) {
        return cube == nullptr || !query.admission.cube || query.admission.cube(cube);
    };
    if (!vertexAdmitted(result.current.vertex)) {
        result.current.vertex = nullptr;
    }
    if (!cubeAdmitted(result.current.cube)) {
        result.current.cube = nullptr;
    }
    if (query.intercepts.empty() && query.viewable.empty()) {
        result.current.vertex = MeshSelectionGeometry::closestVertex(
                query.vertices, query.dimensions, query.morph, pointer).vertex;
        if (!vertexAdmitted(result.current.vertex)) {
            result.current.vertex = nullptr;
        }
        result.changed = previous.vertex != result.current.vertex;
        return result;
    }
    float distance = 1e7f;
    const int intercept = MeshSelectionGeometry::closestInterceptIndex(query.intercepts, pointer.x, 0);
    int free = -1;
    if (intercept >= 0) {
        distance = fabsf(query.intercepts[static_cast<std::size_t>(intercept)].x - pointer.x);
    }
    for (std::size_t index = 0; index < query.viewable.size(); ++index) {
        const auto& vertex = query.viewable[index];
        if (!vertexAdmitted(vertex.vert)) {
            continue;
        }
        if (fabsf(vertex.x - pointer.x) < distance) {
            distance = fabsf(vertex.x - pointer.x);
            free = static_cast<int>(index);
        }
    }
    bool deniedCubeChanged = false;
    result.current.cube = nullptr;
    if (free != -1) {
        result.current.vertex = query.viewable[static_cast<std::size_t>(free)].vert;
        result.current.freeIndex = free;
        result.current.interceptIndex = -1;
    } else if (intercept != -1) {
        result.current.cube = query.intercepts[static_cast<std::size_t>(intercept)].cube;
        if (result.current.cube == nullptr && intercept > 0) {
            result.current.cube = query.intercepts[static_cast<std::size_t>(intercept - 1)].cube;
        }
        if (!cubeAdmitted(result.current.cube)) {
            // Preserve the raw hit's repaint intent without publishing or
            // dereferencing the retired cube.
            deniedCubeChanged = previous.cube != result.current.cube;
            result.current.cube = nullptr;
        }
        result.current.freeIndex = -1;
        result.current.interceptIndex = intercept;
        if (result.current.cube == nullptr) {
            result.current.vertex = MeshSelectionGeometry::matchPhase(query.vertices, query.dimensions.x,
                    query.intercepts[static_cast<std::size_t>(intercept)].x, result.current.vertex).vertex;
        }
    }
    if (intercept != -1) {
        result.current.curveIndex = MeshSelectionGeometry::closestInterceptIndex(query.intercepts, pointer.x, query.padding);
    }
    if (result.current.cube != nullptr) {
        result.current.vertex = MeshSelectionGeometry::closestCorner(
                *result.current.cube, query.dimensions, pointer, query.morph, query.viewport);
        if (vertexAdmitted(result.current.vertex)) {
            jassert(result.current.vertex->owners.contains(result.current.cube));
        }
    }
    if (!vertexAdmitted(result.current.vertex)) {
        result.current.vertex = nullptr;
    }
    result.changed = previous.vertex != result.current.vertex || previous.cube != result.current.cube
            || intercept != previous.interceptIndex || free != previous.freeIndex || deniedCubeChanged;
    return result;
}

std::vector<DepthRange> captureDepthRanges(const Dimensions& dimensions, MorphPositioner& positioner) {
    std::vector<DepthRange> ranges;
    ranges.reserve(dimensions.hidden.size());
    for (int dimension : dimensions.hidden) {
        const float depth = positioner.getDepth(dimension);
        const float base = positioner.getValue(dimension);
        ranges.push_back({ dimension, base, depth });
    }
    return ranges;
}

void prepareViewable(std::vector<DepthVert>& destination, const std::vector<Vertex*>& vertices,
                     const Dimensions& dimensions, const std::vector<DepthRange>& ranges) {
    if (ranges.empty() || vertices.empty()) {
        return;
    }
    destination.clear();
    for (auto* vertex : vertices) {
        bool contained = true;
        for (const auto& range : ranges) {
            contained &= NumberUtils::within(vertex->values[range.dimension], range.base, range.base + range.depth);
        }
        if (contained && vertex->getNumOwners() == 0) {
            float alpha = 1.f;
            for (const auto& range : ranges) {
                if (range.depth != 0) {
                    alpha *= (vertex->values[range.dimension] - range.base) / range.depth;
                }
                alpha *= alpha;
                alpha = juce::jmax(0.f, 1.f - juce::jmin(1.f, alpha));
            }
            destination.emplace_back(vertex->values[dimensions.x], vertex->values[dimensions.y], vertex, alpha);
        }
    }
}

void prepareSelectedFrames(std::vector<VertexFrame>& destination, const std::vector<Vertex*>& selected,
                           const Dimensions& dimensions, const MorphPosition& ownerMorph,
                           const MeshSelectionGeometry::Links& links, bool envelope,
                           VertCube::ReductionData& reduction) {
    destination.clear();
    for (auto* vertex : selected) {
        if (vertex == nullptr) {
            continue;
        }
        auto* cube = vertex->getNumOwners() > 0
                ? MeshSelectionGeometry::closestOwner(*vertex, ownerMorph, envelope, reduction) : nullptr;
        const auto targets = MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, links);
        for (auto* target : targets) {
            const Vertex2 origin(target->values[dimensions.x], target->values[dimensions.y]);
            destination.emplace_back(target, origin);
        }
    }
}

SelectionTransform::Pivots selectionPivots(const std::vector<Vertex*>& selected,
        const Dimensions& dimensions, const MorphPosition& ownerMorph, bool wrapsPhase,
        bool envelope, VertCube::ReductionData& reduction) {
    std::vector<SelectionTransform::PivotPoint> points;
    points.reserve(selected.size());
    for (auto* vertex : selected) {
        if (vertex == nullptr) {
            jassertfalse;
            continue;
        }
        bool timePole = false;
        bool red = false;
        bool blue = false;
        auto* owner = vertex->getNumOwners() > 0
                ? MeshSelectionGeometry::closestOwner(*vertex, ownerMorph, envelope, reduction) : nullptr;
        if (owner != nullptr) {
            owner->getPoles(vertex, timePole, red, blue);
        }
        const Vertex2 position(vertex->values[dimensions.x], vertex->values[dimensions.y]);
        points.push_back(SelectionTransform::pivotPoint(position, wrapsPhase, !(envelope && timePole)));
    }
    return SelectionTransform::pivots(points);
}

MorphPosition interactionMorph(MorphPositioner& positioner, bool ignoreTime, bool scratchesTime,
                              std::optional<int> scratchChannel) {
    auto morph = positioner.getMorphPosition();
    if (ignoreTime) {
        morph.time = 0;
    }
    if (scratchesTime && scratchChannel && positioner.getPrimaryDimension() == Vertex::Time
            && *scratchChannel != CommonEnums::Null) {
        morph.time = positioner.getDistortedTime(*scratchChannel);
    }
    return morph;
}

}
