#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "../Curve/Mesh/VertexValueBatch.h"

class Curve;
class Dimensions;
class MorphPosition;
class VertCube;
class Vertex2;
struct Intercept;

namespace MeshSelectionGeometry {
struct Viewport;
}

class CurveReshapeStrategy {
public:
    struct Frame {
        int curveIndex { -1 };
        float controlY {};
        float scaleY {};
    };

    struct ScaleContext {
        const Dimensions& dimensions;
        const Vertex2& pointer;
        const MorphPosition& interactionMorph;
        const MeshSelectionGeometry::Viewport& viewport;
        std::function<float(int)> rawValue;
        std::function<bool(int)> linked;
    };

    static std::optional<Frame> frame(
            const std::vector<Curve>& curves,
            const std::vector<Intercept>& intercepts,
            int currentIntercept,
            int padding,
            float currentPhase,
            float currentAmp);

    static float sharpnessDelta(
            float gestureStartY,
            float previousPointerY,
            float currentPointerY,
            float controlY,
            float verticalZoom,
            float dragScale,
            float curveScaleY);

    static float applySharpnessDelta(float sharpness, float delta);
    static float movementScale(const VertCube* cube, const ScaleContext& context);
    // Already-applied ordered changes. Invalid scalars restore the applied prefix;
    // ownership admission and preparation remain with the caller.
    static std::optional<VertexValueBatch> applyDelta(const juce::Array<Vertex*>& targets, float delta);
    static float hiddenDimensionScale(
            bool pairedVertexMoves,
            float morphValue,
            float nearValue,
            float farValue);
};
