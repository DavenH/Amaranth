#include <array>

#include <Algo/Oversampler.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Definitions.h>
#include <Util/LogRegions.h>

#include "SynthesizerVoice.h"
#include "SynthFilterVoice.h"
#include "../../Util/CycleEnums.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/Panels/ModMatrixPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"

namespace {
    int toVertexDim(int dim) {
        switch (dim) {
            case CommonEnums::YellowDim: return Vertex::Time;
            case CommonEnums::RedDim:    return Vertex::Red;
            case CommonEnums::BlueDim:   return Vertex::Blue;
            default:                     return CommonEnums::Null;
        }
    }
}

SynthFilterVoice::SynthFilterVoice(SynthesizerVoice* parent, SingletonRepo* repo) :
        CycleBasedVoice(parent, repo)
{
    freqLayers	= &getObj(MeshLibrary).getLayerGroup(LayerGroups::GroupSpect);
    phaseLayers	= &getObj(MeshLibrary).getLayerGroup(LayerGroups::GroupPhase);

    const int maxPartials    = getConstant(MaxCyclePeriod) / 2;
    const double spectMargin = getRealConstant(SpectralMargin);

    magnitudeHints.resize(maxPartials);
    phaseHints.resize(maxPartials);
    phaseScaleRamp.resize(maxPartials);
//	latencyMoveBuff.resize(getConstant(oscLatencySamples));

    phases[Left]			.resize(maxPartials);
    phases[Right]			.resize(maxPartials);
    magnitudes[Left]		.resize(maxPartials);
    magnitudes[Right]		.resize(maxPartials);
    phaseAccumBuffer[Left]	.resize(maxPartials);
    phaseAccumBuffer[Right]	.resize(maxPartials);

    auto& guideCurvePanel = getObj(GuideCurvePanel);

    freqRasterizer.setGuideCurveProvider(&guideCurvePanel);
    freqRasterizer.setWrapsEnds(false);
    freqRasterizer.setCalcDepthDimensions(false);
    freqRasterizer.setXLimits(-(float) spectMargin, 1.f + (float) spectMargin);

    phaseRasterizer.setGuideCurveProvider(&guideCurvePanel);
    phaseRasterizer.setWrapsEnds(false);
    phaseRasterizer.setCalcDepthDimensions(false);
    phaseRasterizer.setXLimits(-(float) spectMargin, 1.f + (float) spectMargin);
    phaseRasterizer.setScalingMode(::Rasterization::PointScalingMode::Bipolar);
    phaseRasterizer.setInterpolateCurves(true);

    cycleCompositeAlgo = Interpolate;
}

void SynthFilterVoice::initialiseNoteExtra(const int midiNoteNumber, const float velocity) {
    spectralCaptureFrameIndex = 0;

    const bool smooth = getDocSetting(ParameterSmoothing);
    MeshLibrary::LayerGroup& timeGroup = getTimeLayerGroup();

    for (int i = 0; i < timeGroup.size(); ++i) {
        if (timeGroup[i].props != nullptr) {
            timeGroup[i].props->updateParameterSmoothing(smooth);
        }
    }

    freqRasterizer.updateOffsetSeeds(
            1,
            GuideCurvePanel::tableSize,
            Rasterization::GuideCurveSeed::voiceLifecycle((uint32_t) parent->random.nextInt()));
    phaseRasterizer.updateOffsetSeeds(
            1,
            GuideCurvePanel::tableSize,
            Rasterization::GuideCurveSeed::voiceLifecycle((uint32_t) parent->random.nextInt()));

    if (parent->flags.haveFFTPhase) {
        CycleDsp::SpectralLayerCore::preparePhaseHarmonicScale(
                phaseScaleRamp.withSize(noteState.numHarmonics));
    }
}

void SynthFilterVoice::calcCycle(VoiceParameterGroup& group) {
    bool doFwdFFT 		= false;
    int oversampleFactor= oversamplers[0]->getOversampleFactor();
    int samplingSize 	= oversampleFactor * noteState.nextPow2;
    int channelCount	= 1;

    noteState.isStereo  = false;
    rastBuf		 	 	= rastBuffer.withSize(noteState.nextPow2);

    for (int i = 0; i < 2; ++i) {
        samplingBufs[i] = layerAccumBuffer[i].withSize(samplingSize);
        accumBufs[i] 	= layerAccumBuffer[i].withSize(noteState.nextPow2);
        magBufs[i] 	 	= magnitudes[i].withSize(noteState.numHarmonics);
        phaseBufs[i]  	= phases[i].withSize(noteState.numHarmonics);

        samplingBufs[i].zero();
    }

    if (parent->flags.haveTime) {
        doFwdFFT = calcTimeDomain(group, samplingSize);
        channelCount = noteState.isStereo ? 2 : 1;

        if (doFwdFFT && oversampleFactor > 1) {
            for (int i = 0; i < channelCount; ++i) {
                // FFT voices are cyclical, so only continuous with self, so instead of
                // previous cycle's tail we need to wrap our own
                oversamplers[i]->resetDelayLine();
                oversamplers[i]->sampleDown(samplingBufs[i], rastBuf, true);

                rastBuf.copyTo(accumBufs[i]);
            }
        }
    }

    bool rightPhasesAreSet = false;

    // forward fft for time-domain cycle
    if (doFwdFFT) {
        for (int c = 0; c < channelCount; ++c) {
            captureSpectralStage(
                    CycleDsp::SpectralStage::TimeFrame,
                    c,
                    accumBufs[c]);
            Transform& fft = audioSource->getFFT(noteState.nextPow2);
            fft.forward(accumBufs[c]);
            fft.getMagnitudes().copyTo(magBufs[c]);
            fft.getPhases().copyTo(phaseBufs[c]);
            captureSpectralStage(
                    CycleDsp::SpectralStage::ForwardFft,
                    c,
                    magBufs[c],
                    phaseBufs[c]);
        }
        if (channelCount == 1) {
            captureSpectralStage(
                    CycleDsp::SpectralStage::TimeFrame,
                    Right,
                    accumBufs[Left]);
            captureSpectralStage(
                    CycleDsp::SpectralStage::ForwardFft,
                    Right,
                    magBufs[Left],
                    phaseBufs[Left]);
        }

        rightPhasesAreSet = noteState.isStereo;
    } else {
        for (int i = 0; i < 2; ++i) {
            magBufs[i].zero();
            phaseBufs[i].zero();
        }

        rightPhasesAreSet = true;
    }

    Buffer<Float32> fftRamp = getObj(LogRegions).getRegion(noteState.lastNoteNumber);

    calcMagnitudeFilters(fftRamp);
    calcPhaseDomain(fftRamp, doFwdFFT, rightPhasesAreSet, channelCount);

    for (int c = 0; c < channelCount; ++c) {
        captureSpectralStage(
                CycleDsp::SpectralStage::PostLayerSpectrum,
                c,
                magBufs[c],
                phaseBufs[c]);
    }
    if (channelCount == 1) {
        captureSpectralStage(
                CycleDsp::SpectralStage::PostLayerSpectrum,
                Right,
                magBufs[Left],
                phaseBufs[Left]);
    }

    // inverse FFT
    for(int c = 0; c < channelCount; ++c) {
        Transform& fft = audioSource->getFFT(noteState.nextPow2);
        CycleDsp::SpectralLayerCore::clearBinsAbove(
                fft.getMagnitudes(),
                fft.getPhases(),
                noteState.numHarmonics);

        magBufs[c].copyTo(fft.getMagnitudes());
        phaseBufs[c].copyTo(fft.getPhases());
        fft.inverse(accumBufs[c]);
    }

    if(! noteState.isStereo) {
        accumBufs[Left].copyTo(accumBufs[Right]);
    }

    for (int c = 0; c < 2; ++c) {
        captureSpectralStage(
                CycleDsp::SpectralStage::ReconstructedFrame,
                c,
                accumBufs[c]);
    }

    jassert(fabsf(accumBufs[0].front()) < 1000);
    jassert(fabsf(accumBufs[1].front()) < 1000);
    ++spectralCaptureFrameIndex;
}

void SynthFilterVoice::captureSpectralStage(
        CycleDsp::SpectralStage stage,
        int channel,
        Buffer<float> primary,
        Buffer<float> secondary) {
    CycleDsp::SpectralStageCaptureSink* capture =
            audioSource->getSpectralStageCaptureForTesting();
    if (capture == nullptr) {
        return;
    }

    capture->capture({
            stage,
            spectralCaptureFrameIndex,
            (uint64_t) jmax(0L, futureFrame.frontier),
            noteState.lastNoteNumber,
            channel,
            primary,
            secondary
    });
}

void SynthFilterVoice::capturePitchClockedCycle(
        int laneIndex,
        int channel,
        uint64_t frontier,
        Buffer<float> samples,
        Buffer<float> composedCycle) {
    CycleDsp::SpectralStageCaptureSink* capture =
            audioSource->getSpectralStageCaptureForTesting();
    if (capture == nullptr) {
        return;
    }

    capture->capture({
            CycleDsp::SpectralStage::PitchClockedCycle,
            spectralCaptureFrameIndex > 0 ? spectralCaptureFrameIndex - 1 : 0,
            frontier,
            noteState.lastNoteNumber,
            channel,
            samples,
            composedCycle,
            laneIndex
    });
}

bool SynthFilterVoice::calcTimeDomain(VoiceParameterGroup& group, int samplingSize) {
    bool requireFwdFFT = false;

    Buffer timeBuf(rastBuffer, samplingSize);

    int layerSize = getTimeLayerGroup().size();

    for (int layerIdx = 0; layerIdx < layerSize; ++layerIdx) {
        MeshLibrary::Layer& layer = parent->meshLib->getLayer(LayerGroups::GroupTime, layerIdx);
        MeshLibrary::Properties& props = *layer.props;

        if (!props.active || !layer.mesh->hasEnoughCubesForCrossSection()) {
            continue;
        }

        MorphPosition position = props.pos[parent->voiceIndex].withTime(
                getScratchTime(props.scratchChan, frame.frontier));
        const bool rendered = CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
                timeRasterizer,
                {
                        layer.mesh,
                        position,
                        0.f,
                        random.nextInt(GuideCurvePanel::tableSize)
                },
                timeBuf);

        if (rendered) {
            std::array<float, 3> morphValues {
                    position.time.getCurrentValue(),
                    position.red.getCurrentValue(),
                    position.blue.getCurrentValue()
            };
            for (int channel = 0; channel < 2; ++channel) {
                captureSpectralStage(
                        CycleDsp::SpectralStage::TimeRaster,
                        channel,
                        timeBuf,
                        { morphValues.data(), (int) morphValues.size() });
            }
            float layerPan = props.pan;
            noteState.isStereo |= fabsf(layerPan - 0.5f) > 0.03f;

            float leftPan, rightPan;
            Arithmetic::getPans(layerPan, leftPan, rightPan);

            samplingBufs[Left].addProduct(timeBuf, leftPan);
            samplingBufs[Right].addProduct(timeBuf, rightPan);

            requireFwdFFT = true;
        }
    }

    return requireFwdFFT;
}

void SynthFilterVoice::prepareSpectralLayers() {
    const auto reserve = [](auto& rasterizer, const auto& layers) {
        Rasterization::VoiceRasterizerPreparation capacity;
        for (const auto& layer : layers) {
            if (layer.mesh != nullptr) {
                capacity.include(*layer.mesh);
            }
        }
        rasterizer.reserveGeometry(capacity.interceptCapacity, capacity.curveCapacity);
    };
    reserve(freqRasterizer, freqLayers->layers);
    reserve(phaseRasterizer, phaseLayers->layers);
}

bool SynthFilterVoice::sampleHarmonics(
        Rasterization::TrilinearMeshRasterizer& rasterizer,
        Mesh& mesh,
        const MorphPosition& position,
        Buffer<float> intervals,
        Buffer<float> output,
        std::vector<int>& hints) {
    auto request = rasterizer.getRequest();
    request.morph = position;
    request.noiseSeed = random.nextInt(GuideCurvePanel::tableSize);
    request.prepareIntegrals = false;
    request.intervalSampleCount = output.size();
    const auto& result = rasterizer.renderWaveform({ mesh, request });
    if (!result.sampleable || !Rasterization::WaveformSampler::hasKnots(result.waveform)) {
        return false;
    }

    // Hints can come from another layer. The sampler validates each bracket.
    rasterizer.sampler().sampleAtIntervals(intervals, output, { hints.data(), (int) hints.size() });
    return true;
}

void SynthFilterVoice::calcMagnitudeFilters(Buffer<Float32> fftRamp) {
    bool wasStereoBeforeLayer 	= noteState.isStereo;

    Buffer harmRast(rastBuffer.withSize(noteState.numHarmonics));

    for(auto& layer : freqLayers->layers) {
        MeshLibrary::Properties& props = *layer.props;

        if (!props.active || !layer.mesh->hasEnoughCubesForCrossSection()) {
            continue;
        }

        const float progress = getScratchTime(props.scratchChan, frame.frontier);
        const MorphPosition position = props.pos[parent->voiceIndex].withTime(progress);

        if (sampleHarmonics(
                freqRasterizer, *layer.mesh, position, fftRamp, harmRast, magnitudeHints)) {
            std::array<float, 3> morph {
                    position.time.getCurrentValue(),
                    position.red.getCurrentValue(),
                    position.blue.getCurrentValue()
            };
            for (int channel = 0; channel < 2; ++channel) {
                captureSpectralStage(
                        CycleDsp::SpectralStage::MagnitudeRaster,
                        channel,
                        harmRast,
                        { morph.data(), (int) morph.size() });
            }

            wasStereoBeforeLayer |= noteState.isStereo;

            float layerPan = props.pan;
            noteState.isStereo |= (fabsf(layerPan - 0.5f) > 0.03f);

            // sound is newly stereo, copy left to the empty right buffer
            if (noteState.isStereo && !wasStereoBeforeLayer) {
                magBufs[Left].copyTo(magBufs[Right]);
                wasStereoBeforeLayer = true;
            }

            float leftPan, rightPan;
            Arithmetic::getPans(layerPan, leftPan, rightPan);

            CycleDsp::SpectralLayerCore::shapeMagnitude(
                    harmRast,
                    props.range,
                    props.mode == Spectrum3D::Additive,
                    noteState.numHarmonics);
            for (int channel = 0; channel < 2; ++channel) {
                captureSpectralStage(
                        CycleDsp::SpectralStage::MagnitudeOperand,
                        channel,
                        harmRast);
            }

            if (props.mode == Spectrum3D::Subtractive) {
                Buffer rightBuffer(phaseAccumBuffer[Left].withSize(noteState.numHarmonics));

                if (noteState.isStereo) {
                    harmRast.copyTo(rightBuffer);

                    if (leftPan > 0.f) {
                        CycleDsp::SpectralLayerCore::applyMultiplicativePan(
                                harmRast,
                                leftPan);

                        magBufs[Left].mul(harmRast);
                    }

                    if (rightPan > 0.f) {
                        CycleDsp::SpectralLayerCore::applyMultiplicativePan(
                                rightBuffer,
                                rightPan);

                        magBufs[Right].mul(rightBuffer);
                    }
                } else {
                    magBufs[Left].mul(harmRast);
                }
            } else {
                magBufs[Left].addProduct(harmRast, leftPan);

                if (noteState.isStereo) {
                    magBufs[Right].addProduct(harmRast, rightPan);
                }
            }
        }
    }
}

void SynthFilterVoice::calcPhaseDomain(Buffer<float> fftRamp,
                                       bool didFwdFFT,
                                       bool rightPhasesAreSet,
                                       int& channelCount)
{
    bool wasStereo = noteState.isStereo;

    Buffer<float> phaseAccBufs[] = {
        // stereo buffer?
        phaseAccumBuffer[Left].withSize(noteState.numHarmonics),
        phaseAccumBuffer[Right].withSize(noteState.numHarmonics)
    };
    Buffer harmRast(rastBuffer.withSize(noteState.numHarmonics));

    if (phaseLayers->size() != 0) {
        phaseAccBufs[Left].zero();
        phaseAccBufs[Right].zero();
    }

    bool haveAnyValidPhaseLayers = false;

    for(auto& layer : phaseLayers->layers) {
        MeshLibrary::Properties& props = *layer.props;

        if (props.active && layer.mesh->hasEnoughCubesForCrossSection()) {
            float layerPan 			= props.pan;
            noteState.isStereo     |= (fabsf(layerPan - 0.5f) > 0.03f);
            haveAnyValidPhaseLayers = true;
        }
    }

    channelCount = noteState.isStereo ? 2 : 1;

    if (haveAnyValidPhaseLayers && parent->flags.haveFFTPhase) {
        // need to copy some stuff if we've got stereo phases up ahead and not already stereo
        if (noteState.isStereo != wasStereo) {
            magBufs[Left].copyTo(magBufs[Right]);

            if (didFwdFFT) {
                phaseBufs[Left].copyTo(phaseBufs[Right]);
                rightPhasesAreSet = true;
            }
        }

        if (!rightPhasesAreSet) {
            phaseBufs[Left].copyTo(phaseBufs[Right]);
        }

        int layerSize = phaseLayers->size();

        for (int i = 0; i < layerSize; ++i) {
            MeshLibrary::Layer& layer 		= phaseLayers->layers[i];
            MeshLibrary::Properties& props 	= *layer.props;

            if(! props.active || ! layer.mesh->hasEnoughCubesForCrossSection()) {
                continue;
            }

            const float progress = getScratchTime(props.scratchChan, frame.frontier);
            const MorphPosition position = props.pos[parent->voiceIndex].withTime(progress);

            if (sampleHarmonics(
                    phaseRasterizer, *layer.mesh, position, fftRamp, harmRast, phaseHints)) {

                std::array<float, 3> morph {
                        position.time.getCurrentValue(),
                        position.red.getCurrentValue(),
                        position.blue.getCurrentValue()
                };
                for (int channel = 0; channel < 2; ++channel) {
                    captureSpectralStage(
                            CycleDsp::SpectralStage::PhaseRaster,
                            channel,
                            harmRast,
                            { morph.data(), (int) morph.size() });
                }

                float pans[2];
                Arithmetic::getPans(props.pan, pans[0], pans[1]);

                float phaseAmpScale = CycleDsp::SpectralLayerCore::phaseOffsetScale(
                        props.range);

                harmRast.mul(phaseAmpScale * MathConstants<float>::twoPi);

                for (int channel = 0; channel < 2; ++channel) {
                    captureSpectralStage(
                            CycleDsp::SpectralStage::PhaseOperand,
                            channel,
                            harmRast);
                }

                for(int c = 0; c < channelCount; ++c) {
                    phaseAccBufs[c].addProduct(harmRast, pans[c]);
                }
            }
        }

        for (int c = 0; c < channelCount; ++c) {
            phaseAccBufs[c].mul(phaseScaleRamp.withSize(noteState.numHarmonics));
            phaseBufs[c].add(phaseAccBufs[c]);
        }
    }
}

void SynthFilterVoice::updateValue(int outputId, int dim, float value) {
    CycleBasedVoice::updateValue(outputId, dim, value);
    MeshLibrary::GroupLayerPair pair = getObj(ModMatrixPanel).toLayerIndex(outputId);

    if (pair.isNotNull()) {
        MeshLibrary::Properties* props = parent->meshLib->getProps(pair.groupId, pair.layerIdx);
        int vertexDim = toVertexDim(dim);

        if (props != nullptr && vertexDim != CommonEnums::Null) {
            props->setDimValue(parent->voiceIndex, vertexDim, value);
        }
    }
}
