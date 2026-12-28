#include "MeshSelectionTransform.h"

#include "../Curve/Mesh/CollisionDetector.h"

namespace MeshSelectionTransform {
namespace {

bool write(Result& result, Vertex* vertex, int dimension, float value) {
    if (vertex == nullptr) {
        return false;
    }
    const VertexValueDelta delta { dimension, vertex->values[dimension], value };
    if (!VertexValueEdit::apply(*vertex, delta)) {
        return false;
    }
    result.packet.writes.push_back({ vertex, delta });
    return true;
}

bool propose(Context& context, const SelectionTransform::Frame& transform, Result& result) {
    for (const auto& moving : context.frames) {
        ++result.work.frameVisits;
        auto* vertex = moving.vert;
        if (vertex == nullptr) {
            return false;
        }
        const auto proposed = SelectionTransform::proposal(transform, moving.origin);
        if ((transform.affectedX && !write(result, vertex, context.dimensions.x, proposed.x))
                || (transform.affectedY && !write(result, vertex, context.dimensions.y, proposed.y))) {
            return false;
        }
        auto limits = context.xLimits;
        if (transform.affectedX) {
            ++result.work.phaseQueries;
            limits = context.phaseLimits(vertex, proposed);
        }
        const auto target = SelectionTransform::limitPosition(transform, proposed, limits, context.yLimits);
        if ((transform.affectedX && !write(result, vertex, context.dimensions.x, target.x))
                || (transform.affectedY && !write(result, vertex, context.dimensions.y, target.y))) {
            return false;
        }
    }
    return true;
}

bool restoreLastValid(Context& context, Result& result) {
    for (const auto& moving : context.frames) {
        ++result.work.rollbackFrameVisits;
        if (!write(result, moving.vert, context.dimensions.x, moving.lastValid.x)
                || !write(result, moving.vert, context.dimensions.y, moving.lastValid.y)) {
            return false;
        }
    }
    return true;
}

void reject(Result& result) {
    const bool restored = result.packet.apply(VertexValueBatch::Direction::Inverse);
    jassert(restored);
    result.packet.writes.clear();
    result.valid = false;
}

}

Result apply(Context& context, const SelectionTransform::Frame& transform) {
    Result result;
    if ((transform.affectedX && !context.phaseLimits)
            || !juce::isPositiveAndBelow(context.dimensions.x, Vertex::numElements)
            || !juce::isPositiveAndBelow(context.dimensions.y, Vertex::numElements)) {
        return result;
    }
    if (!propose(context, transform, result)) {
        reject(result);
        return result;
    }
    if (context.checkCollisions) {
        ++result.work.collisionChecks;
        result.collisionRejected = !context.collision.validate();
    }
    if (result.collisionRejected) {
        if (!restoreLastValid(context, result)) {
            reject(result);
            return result;
        }
    } else {
        for (auto& moving : context.frames) {
            moving.lastValid = Vertex2(moving.vert->values[context.dimensions.x],
                                      moving.vert->values[context.dimensions.y]);
            result.prepareLocal = true;
        }
    }
    result.loweredDetail = !context.frames.empty();
    result.valid = true;
    return result;
}

}
