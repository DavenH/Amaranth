#include <cstdint>
#include <limits>

#include "MeshSelectionGeometry.h"
#include "../Array/BufferXY.h"
#include "../Array/ScopedAlloc.h"
#include "../Util/Arithmetic.h"
#include "../Util/NumberUtils.h"
#include "../Obj/CurveLine.h"

namespace MeshSelectionGeometry {

namespace {

juce::Array<Vertex*> linkedCorners(const VertCube& cube, Vertex* start, const Links& links) {
    const int count = int(links.time) + int(links.red) + int(links.blue);
    if (count == 0) {
        return { start };
    }
    if (count == 1) {
        const int dimension = links.time ? Vertex::Time : links.red ? Vertex::Red : Vertex::Blue;
        return { start, cube.getOtherVertexAlong(dimension, start) };
    }
    if (count == 2) {
        const int dimension = links.time && links.red ? Vertex::Blue
                : links.time && links.blue ? Vertex::Red : Vertex::Time;
        return cube.getFace(dimension, start).toArray();
    }

    return cube.toArray();
}

struct ProjectedQuery {
    float inverseWidth;
    float inverseHeight;
    float y;
    float x;
};

float cornerDistance(
        const Vertex& corner,
        const Vertex& query,
        const Dimensions& dims,
        const Viewport& viewport,
        const ProjectedQuery& projected) {
    float distance = 0;
    for (int dimension = 0; dimension < 5; ++dimension) {
        if (query.values[dimension] < 0) {
            continue;
        }
        const float value = corner.values[dimension];
        float difference = query.values[dimension] - value;
        if (dimension == dims.x) {
            difference = (projected.x - ViewportGeometry::scaleX(value, viewport.bounds, viewport.zoom)) *
                    projected.inverseWidth;
        } else if (dimension == dims.y) {
            difference = (projected.y - ViewportGeometry::scaleY(value, viewport.bounds, viewport.zoom)) *
                    projected.inverseHeight;
        }
        distance += difference * difference;
    }

    return distance;
}

}

int closestInterceptIndex(const std::vector<Intercept>& intercepts, float x, int padding) {
    int closestIndex = -1;
    float closestDistance = std::numeric_limits<float>::max();
    for (int index = 0; index < int(intercepts.size()); ++index) {
        const float distance = fabsf(intercepts[std::size_t(index)].x - x);
        if (distance < closestDistance) {
            closestDistance = distance;
            closestIndex = index;
        }
    }
    return closestIndex < 0 ? -1 : closestIndex + padding;
}

VertexMatch matchPhase(const std::vector<Vertex*>& vertices, int dimension, float x, Vertex* previous) {
    for (int index = 0; index < int(vertices.size()); ++index) {
        auto* vertex = vertices[std::size_t(index)];
        if (fabsf(vertex->values[dimension] - x) < 0.0001f) {
            return { vertex, index };
        }
    }
    return { previous, -1 };
}

PointHit pointListHit(const std::vector<Vertex*>& vertices, const std::vector<Intercept>& intercepts,
        float x, int dimension, Vertex* previous) {
    const int intercept = closestInterceptIndex(intercepts, x);
    if (intercept < 0) {
        return { previous, -1, -1 };
    }
    const auto match = matchPhase(vertices, dimension, intercepts[std::size_t(intercept)].x, previous);
    return { match.vertex, match.index, intercept };
}

VertexMatch closestVertex(const std::vector<Vertex*>& vertices, const Dimensions& dims,
        const MorphPosition& morph, const Vertex2& pointer) {
    Vertex query;
    query[Vertex::Amp] = -1;
    query[Vertex::Phase] = -1;
    query[Vertex::Time] = morph.time;
    query[Vertex::Red] = morph.red;
    query[Vertex::Blue] = morph.blue;
    query[dims.x] = pointer.x;
    if (dims.y != Vertex::Amp) {
        query[dims.y] = pointer.y;
    }
    float minimumDistance = 1e20f;
    VertexMatch closest;
    for (int index = 0; index < int(vertices.size()); ++index) {
        auto* vertex = vertices[std::size_t(index)];
        float distance = 0;
        for (int dimension = 0; dimension < 5; ++dimension) {
            if (query.values[dimension] < 0) {
                continue;
            }
            const float difference = query.values[dimension] - vertex->values[dimension];
            distance += difference * difference;
        }
        if (distance < minimumDistance) {
            minimumDistance = distance;
            closest = { vertex, index };
        }
    }
    return closest;
}

juce::Range<float> adjacentPhaseLimits(const Vertex* vertex, const std::vector<Intercept>& intercepts,
        int dimension, float maximum, juce::Range<float> fallback) {
    return adjacentPhaseLimitsAt(vertex, intercepts, vertex == nullptr ? 0.f : vertex->values[dimension], maximum, fallback);
}

juce::Range<float> adjacentPhaseLimitsAt(const Vertex* vertex, const std::vector<Intercept>& intercepts,
        float lookupPhase, float maximum, juce::Range<float> fallback) {
    if (vertex == nullptr) {
        return fallback;
    }
    for (int index = 0; index < int(intercepts.size()); ++index) {
        const auto& intercept = intercepts[std::size_t(index)];
        if (NumberUtils::within(intercept.x, 0.f, maximum) && vertex->isOwnedBy(intercept.cube)) {
            if (index < int(intercepts.size()) - 1) {
                int next = index + 1;
                while (next + 1 < int(intercepts.size())) {
                    if (intercepts[std::size_t(next)].cube != nullptr) {
                        break;
                    }
                    ++next;
                }
                fallback.setEnd(intercepts[std::size_t(next)].x - 0.0005f);
            }
            if (index > 0) {
                int previous = index - 1;
                while (previous - 1 > 0) {
                    if (intercepts[std::size_t(previous)].cube != nullptr) {
                        break;
                    }
                    --previous;
                }
                fallback.setStart(intercepts[std::size_t(previous)].x + 0.0005f);
            }
            return fallback;
        }
        if (vertex->getNumOwners() == 0 && fabsf(intercept.x - lookupPhase) < 0.0001f) {
            if (index < int(intercepts.size()) - 1) {
                fallback.setEnd(intercepts[std::size_t(index + 1)].x - 0.0005f);
            }
            if (index > 0) {
                fallback.setStart(intercepts[std::size_t(index - 1)].x + 0.0005f);
            }
            return fallback;
        }
    }
    return fallback;
}

bool vertexHit(const Vertex2& world, const Vertex2& local, const Viewport& viewport) {
    const Vertex2 pixel(ViewportGeometry::scaleX(world.x, viewport.bounds, viewport.zoom),
                        ViewportGeometry::scaleY(world.y, viewport.bounds, viewport.zoom));
    return pixel.dist2(local) <= 64.f;
}

CurveHit curveProximity(Buffer<float> waveX, Buffer<float> waveY, const Vertex2& pointer,
        const Viewport& viewport, bool inSelection, float threshold) {
    if (inSelection || waveX.empty() || waveY.empty()) {
        return {};
    }
    const Vertex2 scaledMouse(ViewportGeometry::scaleX(pointer.x, viewport.bounds, viewport.zoom),
                              ViewportGeometry::scaleY(pointer.y, viewport.bounds, viewport.zoom));
    const float lowBound = juce::jlimit(waveX.front(), waveX.back(), ViewportGeometry::invertX(
            int(scaledMouse.x - 3 * threshold), viewport.bounds, viewport.zoom));
    const float highBound = juce::jlimit(waveX.front(), waveX.back(), ViewportGeometry::invertX(
            int(scaledMouse.x + 3 * threshold), viewport.bounds, viewport.zoom));
    int startIndex = Arithmetic::binarySearch(lowBound, waveX);
    int endIndex = Arithmetic::binarySearch(highBound, waveX);
    if (endIndex - startIndex < 10) {
        startIndex = juce::jmax(0, startIndex - 5);
        endIndex = juce::jmin(waveX.size() - 1, endIndex + 5);
    }
    const int size = endIndex - startIndex;
    ScopedAlloc<float> memory(2 * size);
    BufferXY projected;
    projected.x = memory.place(size);
    projected.y = memory.place(size);
    waveX.offset(startIndex).copyTo(projected.x);
    waveY.offset(startIndex).copyTo(projected.y);
    ViewportGeometry::scaleX(projected.x, viewport.bounds, viewport.zoom);
    ViewportGeometry::scaleY(projected.y, viewport.bounds, viewport.zoom);
    for (int index = 0; index < size - 1; ++index) {
        const Vertex2 a(projected[index]);
        const Vertex2 b(projected[index + 1]);
        const float difference = a.dist2(b);
        float distance;
        if (difference == 0) {
            distance = b.dist2(scaledMouse);
        } else {
            const float t = (scaledMouse - a).dot(b - a) / difference;
            if (t < 0) {
                distance = scaledMouse.dist2(a);
            } else if (t > 1) {
                distance = scaledMouse.dist2(b);
            } else {
                const Vertex2 nearest = a + (b - a) * t;
                distance = scaledMouse.dist2(nearest);
            }
        }
        // Preserve the mature geometric comparison's rounding at the threshold.
        if (sqrtf(distance) < threshold) {
            return { true, startIndex + index };
        }
    }
    return { true, -1 };
}

SelectionBox selectionBox(const std::vector<Vertex*>& selected, const Dimensions& dims,
        bool wrapsPhase, const Viewport& viewport) {
    SelectionBox result;
    if (selected.size() < 2) {
        return result;
    }
    const int count = static_cast<int>(selected.size());
    ScopedAlloc<float> memory(2 * count);
    auto x = memory.place(count);
    auto y = memory.place(count);
    for (int index = 0; index < count; ++index) {
        const auto* vertex = selected[static_cast<std::size_t>(index)];
        if (vertex == nullptr || reinterpret_cast<std::uintptr_t>(vertex) < 4096) {
            result.valid = false;
            return result;
        }
        x[index] = vertex->values[dims.x];
        y[index] = vertex->values[dims.y];
        if (dims.y == Vertex::Phase || (dims.x == Vertex::Phase && wrapsPhase)) {
            auto& phase = dims.x == Vertex::Phase ? x[index] : y[index];
            if (phase > 1) {
                phase -= 1;
            }
        }
    }
    return selectionBox({ x.get(), count }, { y.get(), count }, viewport);
}

SelectionBox selectionBox(Buffer<const float> x, Buffer<const float> y, const Viewport& viewport) {
    SelectionBox result;
    if (x.size() != y.size()) {
        result.valid = false;
        return result;
    }
    if (x.size() < 2) {
        return result;
    }
    int left = viewport.normalizationWidth;
    int right = 0;
    int top = 0;
    int bottom = viewport.normalizationHeight;
    for (int index = 0; index < x.size(); ++index) {
        const int ix = juce::roundToInt(ViewportGeometry::scaleX(x[index], viewport.bounds, viewport.zoom));
        const int iy = juce::roundToInt(ViewportGeometry::scaleY(y[index], viewport.bounds, viewport.zoom));
        if (ix < left) {
            left = ix;
        }
        if (ix > right) {
            right = ix;
        }
        if (iy < bottom) {
            bottom = iy;
        }
        if (iy > top) {
            top = iy;
        }
    }
    auto& bounds = result.bounds;
    bounds.setBounds(left, bottom, right - left, top - bottom);
    bounds.expand(10, 10);
    if (bounds.getWidth() < 30) {
        bounds.expand(5, 0);
    }
    if (bounds.getHeight() < 30) {
        bounds.expand(0, 5);
    }
    if (bounds.getX() < 0) {
        bounds.translate(-bounds.getX() + 5, 0);
    }
    if (bounds.getRight() > ViewportGeometry::scaleXNoZoom(1.f, viewport.bounds)) {
        bounds.translate(viewport.normalizationWidth - bounds.getRight() - 5, 0);
    }
    if (bounds.getY() < 0) {
        bounds.translate(0, -bounds.getY() + 5);
    }
    if (bounds.getBottom() > viewport.normalizationHeight) {
        bounds.translate(0, viewport.normalizationHeight - bounds.getBottom() - 5);
    }
    // Direct writes avoid the unbalanced Vertex2 lifetime bookkeeping observed
    // with braced std::array assignment in the GCC 11 Debug reference build.
    result.corners[0].x = float(bounds.getX());
    result.corners[0].y = float(bounds.getY());
    result.corners[1].x = float(bounds.getX());
    result.corners[1].y = float(bounds.getBottom());
    result.corners[2].x = float(bounds.getRight());
    result.corners[2].y = float(bounds.getBottom());
    result.corners[3].x = float(bounds.getRight());
    result.corners[3].y = float(bounds.getY());
    result.active = true;
    return result;
}

std::vector<VertexMatch> pointsInBox(const std::vector<Vertex*>& vertices, const Dimensions& dims,
        const Viewport& viewport, juce::Rectangle<int> box) {
    std::vector<VertexMatch> result;
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        auto* vertex = vertices[index];
        const int x = juce::roundToInt(ViewportGeometry::scaleX(vertex->values[dims.x], viewport.bounds, viewport.zoom));
        const int y = juce::roundToInt(ViewportGeometry::scaleY(vertex->values[dims.y], viewport.bounds, viewport.zoom));
        if (box.contains(x, y)) {
            result.push_back({ vertex, static_cast<int>(index) });
        }
    }
    return result;
}

void constrainSelectionCorners(Vertex2* corners, std::size_t count, int width, int height) {
    for (std::size_t index = 0; index < count; ++index) {
        NumberUtils::constrain(corners[index].x, 0.f, float(width));
        NumberUtils::constrain(corners[index].y, 0.f, float(height));
    }
}

SelectionHandle selectionHandle(const Vertex2* corners, std::size_t count,
        juce::Rectangle<int> bounds, juce::Point<int> pointer) {
    for (std::size_t index = 0; index < count; ++index) {
        CurveLine line(corners[index], corners[(index + 1) % count]);
        const float distance = line.distanceToPoint({ float(pointer.x), float(pointer.y) });
        if (NumberUtils::within(distance, 0.f, 8.f)) {
            return { int(index), false };
        }
    }
    return { -1, bounds.contains(pointer) };
}

juce::Array<Vertex*> linkedTargets(const VertCube* cube, Vertex* start, const Dimensions& dims, const Links& links) {
    juce::Array<Vertex*> targets;
    if (start != nullptr) {
        if (cube != nullptr && dims.numHidden() > 0) {
            targets = linkedCorners(*cube, start, links);
        } else {
            targets.add(start);
        }
    }

    for (int index = targets.size() - 1; index >= 0; --index) {
        if (targets[index] == nullptr) {
            targets.remove(index);
        }
    }

    return targets;
}

Vertex* closestCorner(
        const VertCube& cube,
        const Dimensions& dims,
        const Vertex2& pointer,
        Vertex& query,
        const Viewport& viewport) {
    query.values[dims.x] = pointer.x;
    if (dims.y != Vertex::Amp) {
        query.values[dims.y] = pointer.y;
    }

    const ProjectedQuery projected {
        1 / float(viewport.normalizationWidth),
        1 / float(viewport.normalizationHeight),
        ViewportGeometry::scaleY(query.values[dims.y], viewport.bounds, viewport.zoom),
        ViewportGeometry::scaleX(query.values[dims.x], viewport.bounds, viewport.zoom)
    };

    float minimumDistance = std::numeric_limits<float>::max();
    Vertex* closest = nullptr;
    for (Vertex* corner : cube.lineVerts) {
        const float distance = cornerDistance(*corner, query, dims, viewport, projected);
        if (distance < minimumDistance) {
            minimumDistance = distance;
            closest = corner;
        }
    }

    jassert(closest != nullptr);
    return closest;
}

Vertex* closestCorner(
        const VertCube& cube,
        const Dimensions& dims,
        const Vertex2& pointer,
        const MorphPosition& morph,
        const Viewport& viewport) {
    Vertex query;
    query[Vertex::Phase] = -1.f;
    query[Vertex::Amp] = -1.f;
    query[Vertex::Time] = morph.time;
    query[Vertex::Red] = morph.red;
    query[Vertex::Blue] = morph.blue;
    return closestCorner(cube, dims, pointer, query, viewport);
}

VertCube* closestOwner(
        const Vertex& vertex,
        const MorphPosition& morph,
        bool envelope,
        VertCube::ReductionData& reduction) {
    for (VertCube* owner : vertex.owners) {
        owner->getFinalIntercept(reduction, morph);
        if (reduction.pointOverlaps) {
            return owner;
        }
    }

    // Preserve the original maximum owner distance and strict-first tie behavior.
    float minimumDistance = 10000;
    VertCube* closest = nullptr;
    for (VertCube* owner : vertex.owners) {
        const float distance = morph.distanceTo(owner->getCentroid(envelope));
        if (distance < minimumDistance) {
            closest = owner;
            minimumDistance = distance;
        }
    }

    return closest;
}

}
