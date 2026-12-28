#pragma once

#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/MorphDimensions.h>
#include "Policies/Core/PointScalingPolicy.h"
#include "WaveformBakeWork.h"
#include "../../Inter/Dimensions.h"
#include "../../Obj/MorphPosition.h"

class Mesh;
class HarmonicCurveTable;

namespace Rasterization {
    struct PreparedMeshSlice;
    struct RasterizationRequest {
        int dimensionCount { 3 };
        MorphDimensions::Plane twoDimensionalPlane { MorphDimensions::Plane::RedBlue };
        const PreparedMeshSlice* preparedSlice {};
        Dimensions dims;
        MorphPosition morph;

        PointScalingMode scalingMode { PointScalingMode::Unipolar };
        bool calcDepthDimensions { true };
        bool cyclic { true };
        bool decoupleComponentDeforms {};
        bool integralSampling {};
        bool prepareIntegrals { true };
        // Positive only when the caller will sample ordered intervals exclusively.
        int intervalSampleCount {};
        bool interpolateCurves {};
        bool lowResCurves {};
        bool overrideDimension {};

        int noiseSeed { -1 };
        int overridingDimension { Vertex::Time };
        int primaryViewDimension { Vertex::Time };

        float interceptPadding {};
        float xMinimum {};
        float xMaximum { 1.f };
        WaveformBakeWork* waveformWork {};
        const HarmonicCurveTable* harmonicCurves {};
    };

    struct GeometryRenderCommand {
        Mesh& mesh;
        const RasterizationRequest request;
        const float oscillatorPhase {};
    };

    struct WaveformRenderCommand {
        Mesh& mesh;
        const RasterizationRequest request;
        const float oscillatorPhase {};
    };

    struct PublicationMetadata {
        bool wrapsVertices {};
    };

    inline PointScalingMode pointScalingModeFromLegacy(int scalingType) {
        return PointScalingPolicy::fromLegacyScalingType(scalingType).getMode();
    }

    inline PointScalingMode pointScalingModeFromLegacyFx(int scalingType) {
        return PointScalingPolicy::fromLegacyFxScalingType(scalingType).getMode();
    }
}
