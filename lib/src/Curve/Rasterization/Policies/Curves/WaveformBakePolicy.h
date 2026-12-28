#pragma once

#include <climits>
#include <vector>

#include <App/AppConstants.h>
#include <Array/VecOps.h>
#include <Curve/GuideCurveTableDsp.h>
#include <Curve/HarmonicCurveTable.h>

#include "../../WaveformBuffers.h"
#include "../../WaveformBakeWork.h"
#include "../../GuideCurveOffsetSeeds.h"
#include "CurvePolicies.h"
#include "../../../Curve.h"
#include "../../../GuideCurveProvider.h"
#include "../../../../Obj/MorphPosition.h"
#include "../../Sampling/GuideCurveSampler.h"

namespace Rasterization {
    class WaveformBakePolicy {
    public:
        struct Context {
            bool lowResCurves {};
            bool decoupleComponentDfrms {};
            bool prepareIntegrals { true };
            int intervalSampleCount {};
            int noiseSeed {};
            WaveformBakeWork* work {};

            MorphPosition morph;
            GuideCurveProvider* guideCurveProvider {};
            std::vector<GuideCurveRegion>* guideCurveRegions {};
            const GuideCurveOffsetSeeds* offsetSeeds {};

            WaveformBufferRefs waveform;
        };

        // The measured crossover is near eight segments per interval. Below
        // that, contiguous preparation beats gathering the selected segments.
        static bool deferSlopes(int intervalSampleCount, int knotCount) {
            return intervalSampleCount > 0 && intervalSampleCount <= (knotCount - 1) / 8;
        }

        template<typename AllocateTarget>
        bool build(std::vector<Curve>& curves, Context& context, AllocateTarget allocateTarget) const {
            int totalRes = prepare(curves, context);
            if (totalRes <= 0) {
                return false;
            }

            context.waveform = allocateTarget(totalRes);
            if (!context.waveform.isBound()) {
                return false;
            }
            bake(curves, context);

            return context.waveform.isSampleable();
        }

        int prepare(std::vector<Curve>& curves, const Context& context) const {
            int res = Curve::resolution / 2;
            int totalRes = 0;
            int tableSize = Constants::GuideCurveTableSize;

            for (int i = 0; i < (int) curves.size() - 1; ++i) {
                Curve& thisCurve = curves[i];
                VertCube* cube = thisCurve.b.cube;

                int thisRes = res >> thisCurve.resIndex;
                int nextRes = res >> curves[i + 1].resIndex;

                if (hasComponentGuide(cube, context.guideCurveProvider)) {
                    int numVerts = context.guideCurveProvider->getTableDensity(cube->getCompGuideCurve());
                    int desiredRes = thisRes * (int) ((context.lowResCurves ? 2 : 8) * sqrtf(numVerts) + 0.49f);
                    float scaleRatio = tableSize / float(desiredRes);

                    if (curves.size() == 6) {
                        scaleRatio /= 2.f;
                    }

                    int truncRatio = jlimit(
                            1, PreparedGuideCurveTable::maximumResolutionRatio, int(scaleRatio + 0.5f));
                    thisCurve.curveRes = tableSize / truncRatio;
                } else {
                    thisCurve.curveRes = jmin(thisRes, nextRes);
                }

                totalRes += thisCurve.curveRes;
            }

            return totalRes;
        }

        void bake(std::vector<Curve>& curves, Context& context) const {
            int waveIdx = 0;
            int cumeRes = 0;

            *context.waveform.zeroIndex = 0;
            *context.waveform.oneIndex = INT_MAX / 2;

            for (int c = 0; c < (int) curves.size() - 1; ++c) {
                Curve& thisCurve = curves[c];
                Curve& nextCurve = curves[c + 1];
                int curveRes = thisCurve.curveRes;

                thisCurve.waveIdx = waveIdx;

                if (hasComponentGuide(thisCurve.b.cube, context.guideCurveProvider)) {
                    bakeGuideCurve(thisCurve, nextCurve, context, waveIdx, curveRes);
                } else {
                    bakeInterpolatedCurve(thisCurve, nextCurve, context, waveIdx);
                }

                updateBoundaryIndices(context, cumeRes, curveRes);
                cumeRes += curveRes;
            }

            finalizeBuffers(context, cumeRes);
        }

        void rebakeRange(
                std::vector<Curve>& curves,
                Context& context,
                int firstCurve,
                int endCurve) const {
            jassert(firstCurve >= 0);
            jassert(endCurve <= (int) curves.size() - 1);
            jassert(firstCurve < endCurve);

            const int waveStart = curves[firstCurve].waveIdx;
            int waveEnd = waveStart;

            for (int curveIndex = firstCurve; curveIndex < endCurve; ++curveIndex) {
                Curve& thisCurve = curves[curveIndex];
                Curve& nextCurve = curves[curveIndex + 1];
                int writeIndex = thisCurve.waveIdx;

                if (hasComponentGuide(thisCurve.b.cube, context.guideCurveProvider)) {
                    bakeGuideCurve(
                            thisCurve,
                            nextCurve,
                            context,
                            writeIndex,
                            thisCurve.curveRes);
                } else {
                    bakeInterpolatedCurve(thisCurve, nextCurve, context, writeIndex);
                }

                waveEnd = writeIndex;
            }

            finalizeRange(context, waveStart, waveEnd);
            refreshBoundaryIndex(context, 0.f, context.waveform.zeroIndex, waveStart, waveEnd, false);
            refreshBoundaryIndex(context, 1.f, context.waveform.oneIndex, waveStart, waveEnd, true);
        }

    private:
        static bool hasComponentGuide(VertCube* cube, GuideCurveProvider* guideCurveProvider) {
            return cube != nullptr && guideCurveProvider != nullptr && cube->getCompGuideCurve() >= 0;
        }

        static void bakeGuideCurve(
                Curve& thisCurve,
                Curve& nextCurve,
                Context& context,
                int& waveIdx,
                int curveRes) {
            VertCube* cube = thisCurve.b.cube;
            int compDfrm = cube->getCompGuideCurve();

            Intercept& thisCentre = thisCurve.b;
            Intercept& nextCentre = nextCurve.b;

            GuideCurveProvider::NoiseContext noise;
            noise.noiseSeed   = context.noiseSeed < 0 ? context.morph.time.getCurrentValue() * (float) INT_MAX : context.noiseSeed;

            if (context.offsetSeeds != nullptr) {
                noise.phaseOffset = context.offsetSeeds->phaseAt(compDfrm);
                noise.vertOffset = context.offsetSeeds->verticalAt(compDfrm);
            }

            Buffer<float>& waveX = *context.waveform.waveX;
            Buffer<float>& waveY = *context.waveform.waveY;

            Buffer<Float32> yPortion(waveY + waveIdx, curveRes);
            Buffer<Float32> xPortion(waveX + waveIdx, curveRes);
            float multiplier = thisCentre.shp * cube->guideCurveAbsGain(Vertex::Time);

            if (context.decoupleComponentDfrms) {
                yPortion.zero();

                GuideCurveRegion region;
                region.amplitude   = multiplier;
                region.guideIndex  = cube->getCompGuideCurve();
                region.start       = thisCentre;
                region.end         = nextCentre;

                context.guideCurveRegions->emplace_back(region);
            } else {
                context.guideCurveProvider->sampleScaled(compDfrm, yPortion, noise, multiplier);
            }

            float invSize = 1.f / float(curveRes);
            float curveSlope = invSize * (nextCentre.y - thisCentre.y);
            Buffer<float> temp = xPortion;
            temp.ramp(thisCentre.y, curveSlope);
            yPortion.add(temp);

            float minX = jmin(thisCentre.x, nextCentre.x);
            float maxX = jmax(thisCentre.x, nextCentre.x);

            curveSlope = (maxX - minX) * invSize;
            xPortion.ramp(minX, curveSlope);

            waveIdx += curveRes;
        }

        static void bakeInterpolatedCurve(
                const Curve& thisCurve,
                const Curve& nextCurve,
                Context& context,
                int& waveIdx) {
            constexpr int halfResolution = Curve::resolution / 2;
            const int curveRes = thisCurve.curveRes;
            const int offset = halfResolution >> thisCurve.resIndex;
            float* waveX = context.waveform.waveX->get() + waveIdx;
            float* waveY = context.waveform.waveY->get() + waveIdx;

            if (thisCurve.harmonicCurves != nullptr) {
                thisCurve.harmonicCurves->bakeSpan(thisCurve, nextCurve, waveX, waveY);
                waveIdx += curveRes;
                return;
            }

            const float* transfer = TransferTable::values();
            const auto blend = [&](int count, int thisShift, int nextShift) {
                const int step = Curve::resolution / count;
                for (int i = 0; i < count; ++i) {
                    const float weight = transfer[i * step];
                    const int indexA = offset + (i << thisShift);
                    const int indexB = i << nextShift;
                    const float x1 = thisCurve.transformX[indexA] * (1.f - weight);
                    const float y1 = thisCurve.transformY[indexA] * (1.f - weight);
                    const float x2 = nextCurve.transformX[indexB] * weight;
                    const float y2 = nextCurve.transformY[indexB] * weight;
                    waveX[i] = x1 + x2;
                    waveY[i] = y1 + y2;
                }
            };

            // Full frames and low-resolution envelopes usually have matching halves.
            constexpr int lowResolution = halfResolution >> (Curve::resolutions - 1);
            if (curveRes == halfResolution) {
                blend(halfResolution, 0, 0);
            } else if (curveRes == lowResolution && thisCurve.resIndex == nextCurve.resIndex) {
                blend(lowResolution, 0, 0);
            } else {
                const int delta = nextCurve.resIndex - thisCurve.resIndex;
                blend(curveRes, jmax(0, delta), jmax(0, -delta));
            }
            waveIdx += curveRes;
        }

        static void updateBoundaryIndices(Context& context, int cumeRes, int curveRes) {
            Buffer<float>& waveX = *context.waveform.waveX;

            if (cumeRes > 0 && waveX[cumeRes - 1] <= 0.f && waveX[cumeRes] > 0.f) {
                *context.waveform.zeroIndex = cumeRes - 1;
            } else if (waveX[cumeRes] <= 0.f && waveX[cumeRes + curveRes - 1] > 0.f) {
                for (int i = cumeRes; i < cumeRes + curveRes - 1; ++i) {
                    if (waveX[i] <= 0.f && waveX[i + 1] > 0.f) {
                        *context.waveform.zeroIndex = i;
                        break;
                    }
                }
            }

            if (cumeRes > 0 && waveX[cumeRes - 1] < 1.f && waveX[cumeRes] >= 1.f) {
                *context.waveform.oneIndex = cumeRes - 1;
            } else if (waveX[cumeRes] < 1.f && waveX[cumeRes + curveRes - 1] >= 1.f) {
                for (int i = cumeRes; i < cumeRes + curveRes - 1; ++i) {
                    if (waveX[i] < 1.f && waveX[i + 1] >= 1.f) {
                        *context.waveform.oneIndex = i;
                        break;
                    }
                }
            }
        }

        static void finalizeBuffers(Context& context, int cumeRes) {
            Buffer<float>& waveX = *context.waveform.waveX;
            jassert(waveX.front() == waveX.front());

            if (*context.waveform.zeroIndex == 0 && waveX.front() < 0.f && waveX.back() > 0.f) {
                for (int i = 0; i < cumeRes - 1; ++i) {
                    if (waveX[i] <= 0.f && waveX[i + 1] > 0.f) {
                        *context.waveform.zeroIndex = i;
                    }
                }
            }

            jassert(cumeRes == waveX.size());

            finalizeRange(context, 0, cumeRes);
        }

        static void finalizeRange(
                Context& context,
                int waveStart,
                int waveEnd) {
            Buffer<float>& waveX = *context.waveform.waveX;
            Buffer<float>& waveY = *context.waveform.waveY;
            Buffer<float>& diffX = *context.waveform.diffX;
            Buffer<float>& slope = *context.waveform.slope;
            Buffer<float>& area = *context.waveform.area;

            const int derivativeStart = jmax(0, waveStart - 1);
            const int derivativeEnd = jmin(waveX.size() - 1, waveEnd);
            const int derivativeSize = derivativeEnd - derivativeStart;

            if (context.work != nullptr) {
                context.work->waveformSegments += (uint64_t) derivativeSize;
            }
            if (!context.prepareIntegrals) {
                area.nullify();
                if (deferSlopes(context.intervalSampleCount, waveX.size())) {
                    diffX.nullify();
                    slope.nullify();
                    return;
                }
            }

            if (derivativeSize > 0) {
                Buffer<float> dif = diffX.section(derivativeStart, derivativeSize);
                Buffer<float> slp = slope.section(derivativeStart, derivativeSize);
                VecOps::sub(waveX + derivativeStart + 1, waveX + derivativeStart, dif);
                VecOps::sub(waveY + derivativeStart + 1, waveY + derivativeStart, slp);
                dif.threshLT(minimumSegmentWidth);
                slp.div(dif);
                if (context.work != nullptr) {
                    context.work->preparedSlopes += (uint64_t) derivativeSize;
                }
                if (context.prepareIntegrals) {
                    prepareSegmentIntegrals(context, derivativeStart, derivativeSize);
                }
            }

            if (waveEnd == waveX.size()) {
                diffX.back() = 0.f;
                slope.back() = 0.f;
                if (!area.empty()) {
                    area.back() = 0.f;
                }
            }
        }

        static void prepareSegmentIntegrals(Context& context, int start, int size) {
            // The integrated sampler consumes complete segments as trapezoid areas.
            auto area = context.waveform.area->section(start, size);
            auto diff = context.waveform.diffX->section(start, size);
            VecOps::add(*context.waveform.waveY + start + 1, *context.waveform.waveY + start, area);
            area.mul(diff).mul(0.5f);
            if (context.work != nullptr) {
                context.work->integralSegments += (uint64_t) size;
            }
        }

        static void refreshBoundaryIndex(
                Context& context,
                float boundary,
                int* boundaryIndex,
                int waveStart,
                int waveEnd,
                bool includesBoundary) {
            Buffer<float>& waveX = *context.waveform.waveX;
            const int searchStart = jmax(0, waveStart - 1);
            const int searchEnd = jmin(waveX.size() - 1, waveEnd);
            const auto below = [boundary, includesBoundary](float value) {
                return includesBoundary ? value < boundary : value <= boundary;
            };

            if (searchStart > 0 && !below(waveX[searchStart])) {
                return;
            }

            if (searchEnd < waveX.size() - 1 && below(waveX[searchEnd])) {
                return;
            }

            for (int i = searchStart; i < searchEnd; ++i) {
                if (below(waveX[i]) && !below(waveX[i + 1])) {
                    *boundaryIndex = i;
                    return;
                }
            }
        }
    };
}
