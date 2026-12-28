#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Definitions.h>
#include <Util/Arithmetic.h>
#include <Util/LogRegions.h>
#include <Util/NumberUtils.h>

#include "VisualDsp.h"
#include "../App/CycleMorphDocument.h"
#include "../Audio/Effects/Unison.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Util/CycleEnums.h"

void VisualDsp::calcSpectrogram(int numColumns, const Preparation& preparation) {
    checkFFTColumns(numColumns);

    static const float invSqrtHalf = 1 / sqrtf(0.5f);

    int stage = getSetting(ViewStage);
    int reductionFactor = getSetting(ReductionFactor);

    vector<Column>& timeColumns = stage == ViewStages::PreProcessing ? preEnvCols : postEnvCols;
    auto& morph = getObj(CycleMorphDocument);

    logColumnsNaNOnce(stage == ViewStages::PreProcessing
                      ? "calcSpectrogram input preEnvCols"
                      : "calcSpectrogram input postEnvCols",
                      timeColumns);

    int nextPow2;
    int numHarmonics;

    int numPixels  = preparation.surfaceWidthPixels;
    int fftProcInc = preparation.reduced[FFTStage] ? reductionFactor : 1;
    int spectInc   = spectRasterizer->isDetailReduced() ? reductionFactor : 1;
    int phaseInc   = phaseRasterizer->isDetailReduced() ? reductionFactor : 1;
    int magSize    = numPixels / spectInc;
    int phaseSize  = numPixels / phaseInc;

    auto& meshLib = getObj(MeshLibrary);

    int numTimeColumns = timeColumns.size();
    int timeColInc     = (int) (numTimeColumns / double(numColumns) + 0.5);
    int colMagRatio    = (int) jmax(1., numColumns / double(magSize));
    int colPhaseRatio  = (int) jmax(1., numColumns / double(phaseSize));
    int primeDim       = getSetting(CurrentMorphAxis);
    int midiKey        = primeDim == Vertex::Red ? Constants::LowestMidiNote : morph.getCurrentMidiKey();

    getNumHarmonicsAndNextPower(numHarmonics, nextPow2, midiKey);

    int halfPow2        = nextPow2 / 2;
    int sizeIndex       = sizeToIndex[nextPow2];
    float modTime       = morph.getValue(Vertex::Time);
    double modPan       = getObj(CycleMorphDocument).pan();
    float additiveScale = Arithmetic::calcAdditiveScaling(numHarmonics);

    Transform& fft         = ffts[sizeIndex];
    Buffer<Float32> fftRamp = getObj(LogRegions).getRegion(midiKey);

    MeshLibrary::LayerGroup& magnGroup = meshLib.getLayerGroup(LayerGroups::GroupSpect);
    MeshLibrary::LayerGroup& phaseGroup = meshLib.getLayerGroup(LayerGroups::GroupPhase);

    bool doForwardFFT    = getSetting(TimeEnabled)
            && oscillatorLayers->activeCount(LayerGroups::GroupTime) > 0;
    bool isFilterEnabled = getSetting(FilterEnabled);
    bool isPhaseEnabled  = getSetting(PhaseEnabled);
    bool doInverseFFT    = stage >= ViewStages::PostSpectrum && !timeColumns.empty();

//  jassert(fftBuffer.size() >= nextPow2 + 2);
    jassert(volumeEnv.size() >= numColumns);

    // Int64 end;
    int memorySize = numHarmonics * int(2 + magnGroup.size() + phaseGroup.size()) + numColumns;
    ScopedAlloc<Float32> memory(memorySize);

    Buffer<float> localMaxima    = memory.place(numColumns);
    Buffer<float> workBuffer     = memory.place(numHarmonics);
    Buffer<float> phaseScaleRamp = memory.place(numHarmonics);
    Buffer<float> freqBuffer     = memory.place(magnGroup.size() * numHarmonics);
    Buffer<float> phaseBuffer    = memory.place(phaseGroup.size() * numHarmonics);

    phaseScaleRamp.ramp(1.f, 1.f).sqrt();

    GraphicRasterizer::RenderState freqState;
    GraphicRasterizer::RenderState phaseState;
    auto freqStateScoped = spectRasterizer->preserveState(freqState);
    auto phaseStateScoped = phaseRasterizer->preserveState(phaseState);
    auto batchState = GraphicRasterizer::createAnalysisRenderState(
            GraphicRasterizer::Scaling::Bipolar,
            freqState.pos);

    batchState.pos.time = 0;
    phaseRasterizer->restoreStateFrom(batchState);

    batchState.scalingType = static_cast<int>(GraphicRasterizer::Scaling::Unipolar);
    spectRasterizer->restoreStateFrom(batchState);

    int numPhaseLayers = getObj(MeshLibrary).getLayerGroup(LayerGroups::GroupPhase).size();
    int numSpectLayers = getObj(MeshLibrary).getLayerGroup(LayerGroups::GroupSpect).size();
    phaseRasterizer->updateOffsetSeeds(
            numPhaseLayers,
            GuideCurveProvider::tableSize,
            Rasterization::GuideCurveSeed::visualization(0x50484153u));
    spectRasterizer->updateOffsetSeeds(
            numSpectLayers,
            GuideCurveProvider::tableSize,
            Rasterization::GuideCurveSeed::visualization(0x53504543u));

    Buffer magBuf(fft.getMagnitudes(), numHarmonics);
    Buffer phaseBuf(fft.getPhases(), numHarmonics);

    for (int colIdx = 0, timeColIdx = 0; colIdx < numColumns; ++colIdx, timeColIdx += timeColInc) {
        if (primeDim == Vertex::Red) {
            int lastNumHarmonics = numHarmonics;

            midiKey         = fftPreFXCols[colIdx].midiKey;
            numHarmonics    = fftPreFXCols[colIdx].size();
            fftRamp         = getObj(LogRegions).getRegion(midiKey);
            nextPow2        = timeColumns.empty() ? NumberUtils::nextPower2(numHarmonics * 2) : timeColumns[timeColIdx].size();
            sizeIndex       = sizeToIndex[nextPow2];
            halfPow2        = nextPow2 / 2;

            if (lastNumHarmonics != numHarmonics) {
                additiveScale   = Arithmetic::calcAdditiveScaling(numHarmonics);
                magBuf          = ffts[sizeIndex].getMagnitudes().withSize(numHarmonics);
                phaseBuf        = ffts[sizeIndex].getPhases().withSize(numHarmonics);

                workBuffer      = workBuffer    .withSize(numHarmonics);
                freqBuffer      = freqBuffer    .withSize(magnGroup.size() * numHarmonics);
                phaseBuffer     = phaseBuffer   .withSize(phaseGroup.size() * numHarmonics);
                phaseScaleRamp  = phaseScaleRamp.withSize(numHarmonics);
            }
        }

        if (timeColIdx >= numTimeColumns) {
            timeColIdx = numTimeColumns - 1;
        }

        if (doForwardFFT) {
            logColumnNaNOnce("calcSpectrogram before forward timeColumn", timeColumns[timeColIdx], timeColIdx);
            ffts[sizeIndex].forward(timeColumns[timeColIdx]);
            phaseBuf.add(MathConstants<float>::halfPi);
        } else {
            magBuf.zero();
            phaseBuf.zero();
        }

        if (isFilterEnabled) {
            int fftIdx = jmin(zoomProgress.size() - 1, colIdx * fftProcInc);

            spectRasterizer->getMorphPosition()[primeDim].setValueDirect(zoomProgress[fftIdx]);

            for (int i = 0; i < magnGroup.size(); ++i) {
                Buffer<float> localBuffer(freqBuffer + i * numHarmonics, numHarmonics);
                MeshLibrary::Layer& spectLayer = magnGroup[i];

                if (! spectLayer.props->active || ! spectLayer.mesh->hasEnoughCubesForCrossSection()) {
                    continue;
                }

                float scratchTime = primeDim != Vertex::Time ? modTime : zoomProgress[colIdx * fftProcInc];

                if (primeDim == Vertex::Time && stage >= ViewStages::PostEnvelopes) {
                    getScratchTimeForLayer(spectLayer.props, fftIdx, zoomProgress[colIdx * fftProcInc], scratchTime);
                }

                float relativePan = Arithmetic::getRelativePan(spectLayer.props->pan, modPan);

                if (relativePan == 0.f) {
                    continue;
                }

                if (colIdx % colMagRatio == 0) {
                    spectRasterizer->setNoiseSeed(colIdx * 1997);
                    spectRasterizer->setYellow(scratchTime);
                    spectRasterizer->renderWaveformOnly(spectLayer.mesh, 0.f);

                    auto sampler = spectRasterizer->sampler();
                    if (!sampler.isSampleable()) {
                        localBuffer.zero();
                        continue;
                    }

                    sampler.sampleAtIntervals(fftRamp, localBuffer);

                    float dynamicRange = sqrtf(
                            CycleDsp::SpectralLayerCore::magnitudeRangeScale(spectLayer.props->range));
                    float multiplicand = relativePan;

                    float thresh = powf(1e-19f, 1.f / dynamicRange);
                    localBuffer.threshLT(thresh).pow(dynamicRange);

                    multiplicand *= powf(2.f, dynamicRange);

                    if (spectLayer.props->mode == static_cast<int>(OscillatorLayerState::Mode::Additive)) {
                        multiplicand *= additiveScale * volumeEnv[colIdx * fftProcInc];
                    }

                    localBuffer.mul(multiplicand);
                }

                // need to specify size because with varying-size columns and
                // sparsity mismatches, localbuffer can be larger than magbuf
                Buffer<float> localBuffer2(localBuffer, numHarmonics);

                if (spectLayer.props->mode == static_cast<int>(OscillatorLayerState::Mode::Additive)) {
                    magBuf.add(localBuffer2);
                } else {
                    // todo relative panning oddity here with magnitudes
                    if (relativePan < 1.f) {
                        localBuffer2.add(-1.f).mul(relativePan).add(1.f);
                    }

                    magBuf.mul(localBuffer2);
                }
            }
        }

        if (isPhaseEnabled) {
            int fftIdx = jmin(zoomProgress.size() - 1, colIdx * fftProcInc);

            phaseRasterizer->getMorphPosition()[primeDim].setValueDirect(zoomProgress[fftIdx]);
            workBuffer.zero();

            for (int i = 0; i < phaseGroup.size(); ++i) {
                Buffer localBuffer(phaseBuffer + i * numHarmonics, numHarmonics);

                MeshLibrary::Layer& layer = phaseGroup[i];

                if (! layer.props->active || ! layer.mesh->hasEnoughCubesForCrossSection()) {
                    continue;
                }

                float scratchTime = primeDim != Vertex::Time ? modTime : zoomProgress[colIdx * fftProcInc];

                if (primeDim == Vertex::Time && stage >= ViewStages::PostEnvelopes) {
                    getScratchTimeForLayer(layer.props, fftIdx, zoomProgress[colIdx * fftProcInc], scratchTime);
                }

                if (colIdx % colPhaseRatio == 0) {
                    phaseRasterizer->setNoiseSeed(colIdx * 671);
                    phaseRasterizer->setYellow(scratchTime);
                    phaseRasterizer->renderWaveformOnly(layer.mesh, 0.f);

                    auto sampler = phaseRasterizer->sampler();
                    if (sampler.isSampleable()) {
                        sampler.sampleAtIntervals(fftRamp, localBuffer);

                        double relativePan  = Arithmetic::getRelativePan(layer.props->pan, modPan);
                        float phaseAmpScale = CycleDsp::SpectralLayerCore::phaseOffsetScale(layer.props->range);
                        float multiplicand  = relativePan * phaseAmpScale * MathConstants<float>::twoPi;

                        localBuffer.mul(multiplicand);
                    } else {
                        localBuffer.zero();
                    }
                }

                workBuffer.add(localBuffer);
            }

            workBuffer.mul(phaseScaleRamp);
            phaseBuf.add(workBuffer);
        }

        // remove dc offset

        Buffer fftCol = fftPreFXCols[colIdx];

        // todo do we need to store this data if stage >= postfx ? ? ?
        magBuf.copyTo(fftCol);
        fftCol.mul(2.f);
        Arithmetic::applyLogMapping(fftCol, getConstant(AmpTensionScale));

        fftCol.threshGT(1.f);

        phaseBuf.copyTo(phasePreFXCols[colIdx]);

        if (doInverseFFT) {
            logColumnNaNOnce("calcSpectrogram before inverse fftPreFXCol", fftPreFXCols[colIdx], colIdx);
            phaseBuf.add(-MathConstants<float>::halfPi);

            CycleDsp::SpectralLayerCore::clearBinsAbove(
                    ffts[sizeIndex].getMagnitudes().withSize(halfPow2),
                    ffts[sizeIndex].getPhases().withSize(halfPow2),
                    numHarmonics);

            ffts[sizeIndex].inverse(timeColumns[timeColIdx]);

            logColumnNaNOnce("calcSpectrogram after inverse timeColumn", timeColumns[timeColIdx], timeColIdx);
        }
    }

    bool processUnison = stage >= ViewStages::PostFX && unison->getOrder(false) > 1;

    processFrequency(timeColumns, processUnison);

    // end = ippGetCpuClocks();

    if (getSetting(ViewStage) < ViewStages::PostFX) {
        if (primeDim == Vertex::Time) {
            unwrapPhaseColumns(phasePreFXCols, preparation);
        } else {
            phasePreFXArray.mul(0.5f / MathConstants<float>::pi).add(0.5f);
        }
    }
}

void VisualDsp::unwrapPhaseColumns(vector<Column>& phaseColumns, const Preparation& preparation) {
    if (getSetting(MagnitudeDrawMode)
        && (preparation.reduced[FFTStage] || preparation.reduced[FXStage])) {
        return;
    }

    int numHarmonics = phaseColumns.front().size();
    ScopedAlloc<Float32> memory(phaseColumns.size() + 2 * numHarmonics);

    Buffer<Float32> unwrapped = memory.place(phaseColumns.size());
    Buffer<Float32> maxima   = memory.place(numHarmonics);
    Buffer<Float32> minima   = memory.place(numHarmonics);

    const float pi = MathConstants<float>::pi;
    const float invConst = 0.5f / pi;

    float phaseMin;
    float phaseMax;

    for (int harmIdx = 0; harmIdx < numHarmonics; ++harmIdx) {
        for (int col = 0; col < unwrapped.size(); ++col) {
            unwrapped[col] = phaseColumns[col][harmIdx];
        }

        unwrapped.minmax(phaseMin, phaseMax);

        float diff;
        for (int col = 1; col < unwrapped.size(); ++col) {
            diff = unwrapped[col] - unwrapped[col - 1];
            diff *= invConst;

            if (diff > 0.50001f) {
                unwrapped[col] -= 2 * pi * int(diff + 0.499989999f);
            }

            if (diff < -0.50001f) {
                unwrapped[col] += 2 * pi * int(-diff + 0.499989999f);
            }
        }

        float scaling = 1 / sqrtf(jmax(0.f, float(harmIdx + 1)));
        unwrapped.mul(scaling);

        for (int col = 0; col < unwrapped.size(); ++col) {
            phaseColumns[col][harmIdx] = unwrapped[col];
        }

        unwrapped.minmax(minima[harmIdx], maxima[harmIdx]);
    }

    float maximum       = maxima.max();
    float minimum       = minima.min();
    float realMax       = jmax(fabsf(maximum), fabsf(minimum));

    int& scaleFactor = phaseScaleFactor;
    scaleFactor = ceilf(logf(realMax) / logf(2.f) + 0.5f);
    float invPhaseScale = powf(2, -scaleFactor);

    for (const auto& phaseColumn : phaseColumns) {
        Buffer buf = phaseColumn;
        buf.mul(invPhaseScale).add(0.5f);
    }
}
