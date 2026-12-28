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
        struct Context {
            const RasterizationRequest* request {};
            GuideCurveOffsetSeeds* offsetSeeds {};
            GuideCurveProvider* guideCurveProvider {};
            std::vector<GuideCurveRegion>* guideCurveRegions {};
            int paddingSize { 2 };
        };

        template<typename AllocateTarget>
        bool render(std::vector<Curve>& curves, Context context, AllocateTarget allocateTarget) const {
            jassert(context.request != nullptr);
            jassert(context.offsetSeeds != nullptr);

            applyResolution(curves, *context.request, context.paddingSize);
            return bakeWaveform(
                    curves,
                    *context.request,
                    *context.offsetSeeds,
                    context.guideCurveProvider,
                    context.guideCurveRegions,
                    allocateTarget);
        }

        const RenderResult& renderIntercepts(
                std::vector<Intercept>& intercepts,
                RenderResult& output,
                const RasterizationRequest& request,
            GuideCurveProvider* guideCurveProvider = nullptr,
            GuideCurveOffsetSeeds* offsetSeeds = nullptr) {
            output.clear();
            std::sort(intercepts.begin(), intercepts.end());
            output.intercepts = intercepts;
            return renderResult(output, request, guideCurveProvider, offsetSeeds);
        }

        const RenderResult& renderResult(
                RenderResult& output,
                const RasterizationRequest& request,
                GuideCurveProvider* guideCurveProvider = nullptr,
                GuideCurveOffsetSeeds* offsetSeeds = nullptr) {
            output.clearDerivedOutput();
            output.paddingSize = 2;

            if (output.intercepts.empty()) {
                return output;
            }

            std::sort(output.intercepts.begin(), output.intercepts.end());
            buildCurves(output.intercepts, output, request);

            if (output.curves.size() < 2) {
                return output;
            }

            Context context;
            context.request = &request;
            context.offsetSeeds = offsetSeeds != nullptr ? offsetSeeds : &fallbackOffsetSeeds;
            context.guideCurveProvider = guideCurveProvider;
            context.guideCurveRegions = &output.guideCurveRegions;
            context.paddingSize = output.paddingSize;

            output.sampleable = render(
                    output.curves,
                    context,
                    [&output](int totalRes) {
                        if (!output.placeWaveform(totalRes)) {
                            return WaveformBufferRefs();
                        }
                        return WaveformBufferRefs(output.waveform);
                    });

            return output;
        }

        void rebakeAffectedRange(
                RenderResult& output,
                const RasterizationRequest& request,
                int firstCurve,
                int endCurve,
                GuideCurveProvider* guideCurveProvider = nullptr,
                GuideCurveOffsetSeeds* offsetSeeds = nullptr) {
            if ((!output.curves.empty() && output.curves.front().harmonicCurves != request.harmonicCurves)
                    || (request.prepareIntegrals && output.waveform.area.empty())
                    || (output.waveform.slope.empty() && !WaveformBakePolicy::deferSlopes(
                            request.intervalSampleCount, output.waveform.waveX.size()))
                    || !output.waveform.isSampleable()) {
                renderResult(output, request, guideCurveProvider, offsetSeeds);
                return;
            }
            GuideCurveOffsetSeeds* resolvedOffsetSeeds = offsetSeeds != nullptr
                    ? offsetSeeds
                    : &fallbackOffsetSeeds;

            WaveformBakePolicy::Context bakeContext;
            bakeContext.lowResCurves = request.lowResCurves;
            bakeContext.prepareIntegrals = request.prepareIntegrals;
            bakeContext.intervalSampleCount = request.intervalSampleCount;
            bakeContext.work = request.waveformWork;
            bakeContext.morph = request.morph;
            bakeContext.decoupleComponentDfrms = request.decoupleComponentDeforms;
            bakeContext.noiseSeed = request.noiseSeed;
            bakeContext.guideCurveProvider = guideCurveProvider;
            bakeContext.guideCurveRegions = &output.guideCurveRegions;
            bakeContext.offsetSeeds = resolvedOffsetSeeds;
            bakeContext.waveform = WaveformBufferRefs(output.waveform);

            waveformBuilder.rebakeRange(output.curves, bakeContext, firstCurve, endCurve);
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

        template<typename AllocateTarget>
        bool bakeWaveform(
                std::vector<Curve>& curves,
                const RasterizationRequest& request,
                GuideCurveOffsetSeeds& offsetSeeds,
                GuideCurveProvider* guideCurveProvider,
                std::vector<GuideCurveRegion>* guideCurveRegions,
                AllocateTarget allocateTarget) const {
            WaveformBakePolicy::Context bakeContext;
            bakeContext.lowResCurves = request.lowResCurves;
            bakeContext.prepareIntegrals = request.prepareIntegrals;
            bakeContext.intervalSampleCount = request.intervalSampleCount;
            bakeContext.work = request.waveformWork;
            bakeContext.morph = request.morph;
            bakeContext.decoupleComponentDfrms = request.decoupleComponentDeforms;
            bakeContext.noiseSeed = request.noiseSeed;
            bakeContext.guideCurveProvider = guideCurveProvider;
            bakeContext.guideCurveRegions = guideCurveRegions;
            bakeContext.offsetSeeds = &offsetSeeds;

            return waveformBuilder.build(curves, bakeContext, allocateTarget);
        }

        WaveformBakePolicy waveformBuilder;
        GuideCurveOffsetSeeds fallbackOffsetSeeds;
    };
}
