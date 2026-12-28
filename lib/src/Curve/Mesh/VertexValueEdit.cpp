#include <cmath>

#include "Vertex.h"
#include "VertexValueEdit.h"

namespace {

bool validDimension(int dimension) {
    return dimension >= 0 && dimension < Vertex::numElements;
}

bool validDelta(const VertexValueDelta& delta) {
    return validDimension(delta.dimension)
            && std::isfinite(delta.before)
            && std::isfinite(delta.after);
}

bool validTarget(const Vertex& vertex, int dimension, juce::Range<float> limits) {
    return validDimension(dimension)
            && std::isfinite(vertex.values[dimension])
            && std::isfinite(limits.getStart())
            && std::isfinite(limits.getEnd())
            && limits.getStart() <= limits.getEnd();
}

VertexValueDelta clampedDelta(
        const Vertex& vertex,
        int dimension,
        float requested,
        juce::Range<float> limits) {
    return {
            dimension,
            vertex.values[dimension],
            juce::jlimit(limits.getStart(), limits.getEnd(), requested)
    };
}

}

VertexValueDelta VertexValueDelta::inverse() const {
    return { dimension, after, before };
}

std::optional<VertexValueDelta> VertexValueEdit::prepareAbsolute(
        const Vertex& vertex,
        int dimension,
        float requested,
        juce::Range<float> limits) {
    if (!std::isfinite(requested) || !validTarget(vertex, dimension, limits)) {
        return std::nullopt;
    }
    return clampedDelta(vertex, dimension, requested, limits);
}

std::optional<VertexValueDelta> VertexValueEdit::prepareOffset(
        const Vertex& vertex,
        int dimension,
        float offset,
        juce::Range<float> limits) {
    return prepareOffset(vertex, dimension, (double) offset, limits);
}

std::optional<VertexValueDelta> VertexValueEdit::prepareOffset(
        const Vertex& vertex,
        int dimension,
        double offset,
        juce::Range<float> limits) {
    if (!std::isfinite(offset) || !validTarget(vertex, dimension, limits)) {
        return std::nullopt;
    }

    // Clamp after float storage rounding, including overflow from finite operands.
    const float requested = (float) ((double) vertex.values[dimension] + offset);
    return clampedDelta(vertex, dimension, requested, limits);
}

bool VertexValueEdit::canApply(const Vertex& vertex, const VertexValueDelta& delta) {
    return validDelta(delta) && vertex.values[delta.dimension] == delta.before;
}

bool VertexValueEdit::apply(Vertex& vertex, const VertexValueDelta& delta) {
    if (!canApply(vertex, delta)) {
        return false;
    }
    vertex.values[delta.dimension] = delta.after;
    return true;
}

std::optional<VertexValueDelta> VertexValueEdit::compose(
        const VertexValueDelta& accumulated,
        const VertexValueDelta& movement) {
    if (!validDelta(accumulated) || !validDelta(movement)
            || accumulated.dimension != movement.dimension
            || accumulated.after != movement.before) {
        return std::nullopt;
    }
    return VertexValueDelta { accumulated.dimension, accumulated.before, movement.after };
}
