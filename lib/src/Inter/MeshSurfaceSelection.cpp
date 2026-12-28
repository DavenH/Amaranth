#include "MeshSurfaceSelection.h"
#include "../Curve/Rasterization/Interpolation/TrilinearMeshSlicer.h"
#include "../Util/NumberUtils.h"

namespace MeshSurfaceSelection {

void appendPairs(std::vector<SimpleIcpt>& destination, const std::vector<VertCube*>& cubes,
                 const Slice& slice, VertCube::ReductionData& reduction) {
    for (auto* cube : cubes) {
        Rasterization::TrilinearMeshSlicer().slice(*cube, slice.dimensions.x, reduction, slice.morph);
        if (!reduction.lineOverlaps) {
            continue;
        }

        const float ax = reduction.v0.values[slice.dimensions.x];
        float ay = reduction.v0.values[slice.dimensions.y];
        const float bx = reduction.v1.values[slice.dimensions.x];
        float by = reduction.v1.values[slice.dimensions.y];

        if (slice.wraps) {
            if ((ay > 1) != (by > 1)) {
                destination.emplace_back(ax, ay - 1, cube, false, true);
                destination.emplace_back(bx, by - 1, cube, true, true);
            } else if (ay > 1 && by > 1) {
                ay -= 1.f;
                by -= 1.f;
            }
        } else {
            NumberUtils::constrain(ay, slice.yLimits);
            NumberUtils::constrain(by, slice.yLimits);
        }

        destination.emplace_back(ax, ay, cube, false);
        destination.emplace_back(bx, by, cube, true);
    }
}

std::vector<MeshSelectionGeometry::VertexMatch> interceptsInBox(
        const std::vector<SimpleIcpt>& pairs, const Dimensions& dimensions, const MorphPosition& interactionMorph,
        const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box,
        const std::function<int(Vertex*)>& indexOf, const Admission& admission, BoxCounts* work) {
    std::vector<MeshSelectionGeometry::VertexMatch> result;
    for (const auto& pair : pairs) {
        if (work != nullptr) {
            ++work->pairVisits;
        }
        const int x = juce::roundToInt(ViewportGeometry::scaleX(pair.x, viewport.bounds, viewport.zoom));
        const int y = juce::roundToInt(ViewportGeometry::scaleY(pair.y, viewport.bounds, viewport.zoom));
        if (box.contains(x, y) && pair.parent != nullptr
                && (!admission.cube || admission.cube(pair.parent))) {
            const Vertex2 adjusted(pair.x, pair.y + (pair.isWrapped ? 1.f : 0.f));
            if (work != nullptr) {
                ++work->cornerQueries;
            }
            auto* vertex = MeshSelectionGeometry::closestCorner(
                    *pair.parent, dimensions, adjusted, interactionMorph, viewport);
            if (!admission.vertex || admission.vertex(vertex)) {
                result.push_back({ vertex, indexOf ? indexOf(vertex) : -1 });
            }
        }
    }
    return result;
}

Result locate(const Query& query, const Vertex2& pointer, const Current& previous,
              const InteractionMorph& morph) {
    Result result { previous };
    float minimumDistance = 1e7f;
    float distance = 0;

    if (query.pairs.empty() && query.viewable.empty()) {
        result.current.interceptIndex = -1;
        result.current.freeIndex = -1;
        return result;
    }

    int closestViewable = -1;
    int closestIntercept = -1;
    bool viewableIsClosest = true;
    const float inverseWidth = 1 / float(query.viewport.normalizationWidth);
    const float inverseHeight = 1 / float(query.viewport.normalizationHeight);
    const float screenX = ViewportGeometry::scaleX(pointer.x, query.viewport.bounds, query.viewport.zoom);
    const float screenY = ViewportGeometry::scaleY(pointer.y, query.viewport.bounds, query.viewport.zoom);

    int index = 0;
    for (const auto& vertex : query.viewable) {
        if (query.admission.vertex && !query.admission.vertex(vertex.vert)) {
            ++index;
            continue;
        }
        const float diffX = (ViewportGeometry::scaleX(vertex.x, query.viewport.bounds, query.viewport.zoom) - screenX)
                * inverseWidth;
        const float diffY = (ViewportGeometry::scaleY(vertex.y, query.viewport.bounds, query.viewport.zoom) - screenY)
                * inverseHeight;
        distance = diffX * diffX + diffY * diffY;
        if (distance < minimumDistance) {
            minimumDistance = distance;
            closestViewable = index;
        }
        ++index;
    }

    index = 0;
    for (const auto& intercept : query.pairs) {
        if (query.admission.cube && !query.admission.cube(intercept.parent)) {
            ++index;
            continue;
        }
        const float diffX = (ViewportGeometry::scaleX(intercept.x, query.viewport.bounds, query.viewport.zoom) - screenX)
                * inverseWidth;
        const float diffY = (ViewportGeometry::scaleY(intercept.y, query.viewport.bounds, query.viewport.zoom) - screenY)
                * inverseHeight;
        distance = diffX * diffX + diffY * diffY;
        if (distance < minimumDistance) {
            viewableIsClosest = false;
            minimumDistance = distance;
            closestIntercept = index;
        }
        ++index;
    }

    if (closestViewable == -1 && closestIntercept == -1) {
        result.current.cube = nullptr;
        result.current.vertex = nullptr;
        result.current.interceptIndex = -1;
        result.current.freeIndex = -1;
        result.changed = previous.interceptIndex != -1 || previous.freeIndex != -1;
        return result;
    }

    if (viewableIsClosest) {
        result.current.cube = nullptr;
        result.current.vertex = query.viewable[closestViewable].vert;
        result.current.freeIndex = closestViewable;
        result.current.interceptIndex = -1;
        result.changed = previous.freeIndex != result.current.freeIndex;
    } else {
        const auto& intercept = query.pairs[closestIntercept];
        Vertex2 adjustedPointer = pointer;
        if (intercept.isWrapped) {
            adjustedPointer.y += 1.f;
        }
        result.current.cube = intercept.parent;
        result.current.interceptIndex = closestIntercept;
        result.current.freeIndex = -1;
        result.current.vertex = MeshSelectionGeometry::closestCorner(
                *result.current.cube, query.dimensions, adjustedPointer, morph(), query.viewport);
        result.changed = previous.interceptIndex != result.current.interceptIndex;
    }

    result.repaint = result.changed;
    return result;
}

}
