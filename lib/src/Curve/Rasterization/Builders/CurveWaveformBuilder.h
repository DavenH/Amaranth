#pragma once

#include <algorithm>
#include <vector>

#include "../GuideCurveOffsetSeeds.h"
#include "../Policies/Core/PaddingPolicy.h"
#include "../Policies/Curves/CurvePolicies.h"
#include "../Policies/Curves/WaveformBakePolicy.h"
#include "../RasterizationRequest.h"
#include "../RenderResult.h"
#include "../../Curve.h"

namespace Rasterization {
    class CurveWaveformBuilder {
    public:
        static bool bakePreparedCurves(
                RenderResult& output,
                const RasterizationRequest& request,
                GuideCurveProvider* provider,
                const GuideCurveOffsetSeeds& offsets) {
            if (output.curves.size() < 2) {
                return false;
            }

            applyResolution(output.curves, request, output.paddingSize);
            if (request.decoupleComponentDeforms) {
                output.guideCurveRegions.clear();
            }
            WaveformBakePolicy::Context context {
                    request, offsets, provider, &output.guideCurveRegions
            };
            return WaveformBakePolicy().build(output.curves, context, [&output](int totalRes) {
                if (!output.placeWaveform(totalRes)) {
                    return WaveformBufferRefs();
                }
                return WaveformBufferRefs(output.waveform);
            });
        }

        static const RenderResult& renderIntercepts(
                std::vector<Intercept>& intercepts,
                RenderResult& output,
                const RasterizationRequest& request,
                GuideCurveProvider* guideCurveProvider = nullptr,
                const GuideCurveOffsetSeeds& offsets = noOffsets) {
            output.clear();
            std::sort(intercepts.begin(), intercepts.end());
            output.intercepts = intercepts;
            return renderResult(output, request, guideCurveProvider, offsets);
        }

        static const RenderResult& renderResult(
                RenderResult& output,
                const RasterizationRequest& request,
                GuideCurveProvider* guideCurveProvider,
                const GuideCurveOffsetSeeds& offsets) {
            output.clearDerivedOutput();
            output.paddingSize = 2;

            if (output.intercepts.empty()) {
                return output;
            }

            std::sort(output.intercepts.begin(), output.intercepts.end());
            buildCurves(output.intercepts, output, request);

            output.sampleable = bakePreparedCurves(output, request, guideCurveProvider, offsets);
            return output;
        }

        static void rebakeAffectedRange(
                RenderResult& output,
                const RasterizationRequest& request,
                int firstCurve,
                int endCurve,
                GuideCurveProvider* guideCurveProvider = nullptr,
                const GuideCurveOffsetSeeds& offsets = noOffsets) {
            if ((!output.curves.empty() && output.curves.front().harmonicCurves != request.harmonicCurves)
                    || (request.prepareIntegrals && output.waveform.area.empty())
                    || (output.waveform.slope.empty() && !WaveformBakePolicy::deferSlopes(
                            request.intervalSampleCount, output.waveform.waveX.size()))
                    || !output.waveform.isSampleable()) {
                renderResult(output, request, guideCurveProvider, offsets);
                return;
            }
            WaveformBakePolicy::Context bakeContext {
                    request, offsets,
                    guideCurveProvider, &output.guideCurveRegions, WaveformBufferRefs(output.waveform)
            };
            WaveformBakePolicy().rebakeRange(output.curves, bakeContext, firstCurve, endCurve);
            output.sampleable = bakeContext.waveform.isSampleable();
        }

    private:
        static void buildCurves(
                std::vector<Intercept>& intercepts,
                RenderResult& output,
                const RasterizationRequest& request) {
            if (request.cyclic) {
                PaddingPolicyContext context;
                context.interceptPadding = request.interceptPadding;
                output.paddingSize = CyclicPaddingPolicy(context).build(
                        intercepts,
                        output.curves,
                        output.frontPadding,
                        output.backPadding);
            } else {
                PaddingPolicyContext context;
                context.minimumX = request.xMinimum;
                context.maximumX = request.xMaximum;
                output.paddingSize = NonCyclicPaddingPolicy(context).build(intercepts, output.curves);
            }
        }

        static void applyResolution(
                std::vector<Curve>& curves,
                const RasterizationRequest& request,
                int paddingSize) {
            CurveResolutionPolicy::Context context;
            context.lowResCurves = request.lowResCurves;
            context.integralSampling = request.integralSampling;
            context.interpolateCurves = request.interpolateCurves;
            context.paddingSize = paddingSize;
            CurveResolutionPolicy().apply(curves, context);

            CurveWaveformPreparationPolicy().apply(curves, request.harmonicCurves);
        }

        inline static const GuideCurveOffsetSeeds noOffsets;
    };
}
