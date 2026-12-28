#include <algorithm>
#include <cmath>

#include "CurveReshapeStrategy.h"
#include "MeshSelectionGeometry.h"
#include "../Curve/Curve.h"
#include "../Curve/Mesh/Intercept.h"

std::optional<CurveReshapeStrategy::Frame> CurveReshapeStrategy::frame(
        const std::vector<Curve>& curves,
        const std::vector<Intercept>& intercepts,
        int currentIntercept,
        int padding,
        float currentPhase,
        float currentAmp) {
    const int index = currentIntercept >= 0 ? currentIntercept + padding
            : MeshSelectionGeometry::closestInterceptIndex(intercepts, currentPhase, padding);
    if (index < 0 || index >= static_cast<int>(curves.size())) {
        return std::nullopt;
    }
    const float controlY = currentIntercept >= 0 && currentIntercept < static_cast<int>(intercepts.size())
            ? intercepts[static_cast<std::size_t>(currentIntercept)].y : currentAmp;
    return Frame { index, controlY, curves[static_cast<std::size_t>(index)].tp.scaleY };
}

float CurveReshapeStrategy::sharpnessDelta(
        float gestureStartY,
        float previousPointerY,
        float currentPointerY,
        float controlY,
        float verticalZoom,
        float dragScale,
        float curveScaleY) {
    const float directionTowardControl = gestureStartY < controlY ? 1.f : -1.f;
    const float movement = currentPointerY - previousPointerY;
    return movement * directionTowardControl * dragScale
            / (sqrtf(verticalZoom) * (0.1f + curveScaleY));
}

float CurveReshapeStrategy::applySharpnessDelta(float sharpness, float delta) {
    return std::clamp(sharpness + delta, 0.f, 1.f);
}

float CurveReshapeStrategy::movementScale(const VertCube* cube, const ScaleContext& context) {
    if (cube == nullptr) {
        return 1.f;
    }
    const auto* near = MeshSelectionGeometry::closestCorner(
            *cube, context.dimensions, context.pointer, context.interactionMorph, context.viewport);
    float scale = 1.f;
    for (int dimension : context.dimensions.hidden) {
        const auto* far = cube->getOtherVertexAlong(dimension, near);
        const float position = context.rawValue(dimension);
        scale *= hiddenDimensionScale(context.linked(dimension), position,
                near->values[dimension], far->values[dimension]);
    }
    return scale;
}

std::optional<VertexValueBatch> CurveReshapeStrategy::applyDelta(
        const juce::Array<Vertex*>& targets, float delta) {
    VertexValueBatch packet;
    packet.writes.reserve(static_cast<std::size_t>(targets.size()));
    for (auto* vertex : targets) {
        if (vertex != nullptr) {
            const float previous = vertex->values[Vertex::Curve];
            const VertexValueDelta edit { Vertex::Curve, previous, applySharpnessDelta(previous, delta) };
            if (VertexValueEdit::apply(*vertex, edit)) {
                if (edit.changed()) {
                    packet.writes.push_back({ vertex, edit });
                }
                continue;
            }
        }
        const bool restored = packet.apply(VertexValueBatch::Direction::Inverse);
        jassert(restored);
        return std::nullopt;
    }
    return packet;
}

float CurveReshapeStrategy::hiddenDimensionScale(
        bool pairedVertexMoves,
        float morphValue,
        float nearValue,
        float farValue) {
    if (pairedVertexMoves) {
        return 1.f;
    }

    const float maximumDistance = std::max(
            fabsf(morphValue - nearValue),
            fabsf(morphValue - farValue));
    return maximumDistance < 0.0001f
            ? 1.f
            : fabsf(nearValue - farValue) / maximumDistance;
}
