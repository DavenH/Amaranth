#include <algorithm>
#include <cmath>

#include "SelectionTransform.h"

namespace SelectionTransform {
namespace {

void transformAxis(Buffer<const float> origin, Buffer<float> target, bool affected, bool moving,
                   float displacement, float scale, float pivot, juce::Range<float> limits) {
    VecOps::copy(origin.get(), target.get(), origin.size());
    if (!affected) {
        return;
    }
    if (moving) {
        target.add(displacement);
    } else {
        // Keep the original subtract, multiply, add rounding boundaries.
        target.sub(pivot).mul(scale).add(pivot);
    }
    target.clip(limits.getStart(), limits.getEnd());
}

}

PivotPoint pivotPoint(const Vertex2& position, bool wrapsPhase, bool includeInCentre) {
    PivotPoint result;
    result.position = position;
    if (result.position.x >= 1 && wrapsPhase) {
        result.position.x -= 1;
    }
    result.includeInCentre = includeInCentre;
    return result;
}

Pivots pivots(const std::vector<PivotPoint>& points) {
    float left = 100.f;
    float right {};
    float top {};
    float bottom = 1.f;
    float centreX {};
    float centreY {};
    int included {};
    // Sparse inclusion and ordered accumulation preserve the original pivot
    // rounding; a reassociated vector sum would change its arithmetic mean.
    for (const auto& point : points) {
        left = point.position.x < left ? point.position.x : left;
        right = point.position.x > right ? point.position.x : right;
        bottom = point.position.y < bottom ? point.position.y : bottom;
        top = point.position.y > top ? point.position.y : top;
        if (point.includeInCentre) {
            centreX += point.position.x;
            centreY += point.position.y;
            ++included;
        }
    }
    centreX *= 1.f / float(included);
    centreY *= 1.f / float(included);
    Pivots result;
    result[0].x = left;
    result[0].y = centreY;
    result[1].x = centreX;
    result[1].y = top;
    result[2].x = right;
    result[2].y = centreY;
    result[3].x = centreX;
    result[3].y = bottom;
    result[4].x = centreX;
    result[4].y = centreY;
    return result;
}

Frame frame(int handle, bool centred, const Vertex2& start, const Vertex2& current,
            juce::Rectangle<int> expandedBox, const MeshSelectionGeometry::Viewport& viewport,
            const Pivots& pivots) {
    Frame result;
    result.handle = handle;
    result.affectedX = handle == 0 || handle == 2 || handle == 4;
    result.affectedY = handle == 1 || handle == 3 || handle == 4;
    result.displacement = current - start;
    if (handle == 4) {
        return result;
    }
    result.displacement.x /= viewport.zoom.w;
    result.displacement.y /= viewport.zoom.h;
    if (result.affectedX) {
        const float width = ViewportGeometry::invertXNoZoom(expandedBox.getWidth(), viewport.bounds);
        result.scale = handle == 0 ? 1.f - result.displacement.x / width
                                  : 1.f + result.displacement.x / width;
        result.pivot = pivots[centred ? 4 : (handle == 0 ? 2 : 0)].x;
    } else if (result.affectedY) {
        const float height = ViewportGeometry::invertYNoZoom(expandedBox.getHeight(), viewport.bounds) - 1.f;
        result.scale = handle == 1 ? 1.f + result.displacement.y / height
                                  : 1.f - result.displacement.y / height;
        result.pivot = pivots[centred ? 4 : (handle == 1 ? 1 : 3)].y;
        if (fabsf(result.scale) < 0.001f) {
            result.scale = result.scale < 0.f ? -0.001f : 0.001f;
        }
    }
    return result;
}

Vertex2 proposal(const Frame& frame, const Vertex2& origin) {
    Vertex2 result(origin);
    if (frame.affectedX) {
        result.x = frame.handle == 4 ? origin.x + frame.displacement.x
                : (origin.x - frame.pivot) * frame.scale + frame.pivot;
    }
    if (frame.affectedY) {
        result.y = frame.handle == 4 ? origin.y + frame.displacement.y
                : (origin.y - frame.pivot) * frame.scale + frame.pivot;
    }
    return result;
}

Vertex2 limitPosition(const Frame& frame, Vertex2 value,
                      juce::Range<float> xLimits, juce::Range<float> yLimits) {
    if (frame.affectedX) {
        value.x = juce::jlimit(xLimits.getStart(), xLimits.getEnd(), value.x);
    }
    if (frame.affectedY) {
        value.y = juce::jlimit(yLimits.getStart(), yLimits.getEnd(), value.y);
    }
    return value;
}

Vertex2 position(const Frame& frame, const Vertex2& origin,
                 juce::Range<float> xLimits, juce::Range<float> yLimits) {
    return limitPosition(frame, proposal(frame, origin), xLimits, yLimits);
}

void apply(const Frame& frame, Buffer<const float> originX, Buffer<const float> originY,
           BufferXY target, juce::Range<float> xLimits, juce::Range<float> yLimits) {
    jassert(originX.size() == originY.size() && originX.size() == target.x.size()
            && originY.size() == target.y.size());
    if (originX.empty() || originX.size() != originY.size() || originX.size() != target.x.size()
            || originY.size() != target.y.size()) {
        return;
    }
    transformAxis(originX, target.x, frame.affectedX, frame.handle == 4,
                  frame.displacement.x, frame.scale, frame.pivot, xLimits);
    transformAxis(originY, target.y, frame.affectedY, frame.handle == 4,
                  frame.displacement.y, frame.scale, frame.pivot, yLimits);
}

void transformCorners(const Frame& frame, const Vertex2* origins, Vertex2* target,
                      std::size_t count, const MeshSelectionGeometry::Viewport& viewport) {
    const float pivot = frame.affectedX ? ViewportGeometry::scaleX(frame.pivot, viewport.bounds, viewport.zoom)
                                      : ViewportGeometry::scaleY(frame.pivot, viewport.bounds, viewport.zoom);
    for (std::size_t index = 0; index < count; ++index) {
        target[index] = origins[index];
        if (frame.handle != 4 && frame.affectedX) {
            target[index].x = (origins[index].x - pivot) * frame.scale + pivot;
        } else if (frame.handle != 4 && frame.affectedY) {
            target[index].y = (origins[index].y - pivot) * frame.scale + pivot;
        }
    }
    MeshSelectionGeometry::constrainSelectionCorners(target, count, viewport.normalizationWidth, viewport.normalizationHeight);
}

juce::Rectangle<int> marquee(juce::Point<float> start, juce::Point<float> current) {
    const auto origin = start.roundToInt();
    const auto offset = (current - start).roundToInt();
    const int left = origin.x + juce::jmin(0, offset.x);
    const int top = origin.y + juce::jmin(0, offset.y);
    return { left, top, juce::jmax(0, offset.x) - juce::jmin(0, offset.x),
             juce::jmax(0, offset.y) - juce::jmin(0, offset.y) };
}

bool mergeSelection(std::vector<Vertex*>& selected, const std::vector<Vertex*>& affected, bool removing) {
    bool changed {};
    for (auto* vertex : affected) {
        if (vertex == nullptr) {
            continue;
        }
        const auto found = std::find(selected.begin(), selected.end(), vertex);
        if (found != selected.end() && removing) {
            selected.erase(found);
            changed = true;
        } else if (found == selected.end() && !removing) {
            selected.push_back(vertex);
            changed = true;
        }
    }
    return changed;
}

}
