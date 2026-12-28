#include <cmath>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <Audio/CycleDsp/VoiceDeclick.h>
#include <Audio/PluginProcessor.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Util/Arithmetic.h>

#include "CycleBasedVoice.h"
#include "SynthesizerVoice.h"

#include "Algo/Resampling.h"
#include "../SynthAudioSource.h"
#include "../CycleDefs.h"
#include "../../UI/Panels/ModMatrixPanel.h"
#include "../../UI/Panels/OscControlPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Util/CycleEnums.h"

SynthesizerVoice::SynthesizerVoice(int voiceIndex, SingletonRepo* repo) :
        SingletonAccessor(repo, "SynthesizerVoice")
    , 	filterVoice				(this, repo)
    , 	unisonVoice				(this, repo)
    , 	currentVoice			(&unisonVoice)

    , 	velocity				(1.f)
    , 	octave					(0)
    , 	renderBuffer			(2)
    , 	voiceIndex				(voiceIndex)
    , 	attackSamplePos			(0)
    , 	releaseSamplePos		(0)
    , 	blockStartOffset		(0)
    , 	currentLatencySamples	(0)
    , 	latencyFillerSamplesLeft(0)
    ,	volumeGroup				(LayerGroups::GroupVolume)
    ,	pitchGroup				(LayerGroups::GroupPitch)
    ,	scratchGroup			(LayerGroups::GroupScratch)
{
    audioSource = &getObj(SynthAudioSource);
    unison 		= &audioSource->getUnison();
    modMatrix	= &getObj(ModMatrixPanel);
    meshLib		= &getObj(MeshLibrary);

    envGroups[0] = &volumeGroup;
    envGroups[1] = &pitchGroup;
    envGroups[2] = &scratchGroup;

    auto& guideCurveProvider = getObj(GuideCurvePanel);

    for (auto group: envGroups) {
        group->envGroup.emplace_back(EnvRasterizer(&guideCurveProvider, "EnvRasterizer" + String(group->layerGroup) + "_0"), 0);

        EnvRenderContext& last = group->envGroup.back();
        last.rast.setWantOneSamplePerCycle(true);
        last.rast.setLowresCurves(true);
    }

    EnvRasterizer& volume = volumeGroup.envGroup.front().rast;
    volume.setWantOneSamplePerCycle(false);
    volume.setLowresCurves(false);

    for (auto& i: chanMemory) {
        i.resize(getConstant(MaxBufferSize));
    }

    flags.fadingIn = true;
    flags.fadingOut = false;
    flags.playing = false;

    pitchWheelValue.setSmoothingActivity(false);
}

void SynthesizerVoice::setRandomSeedForTesting(int64 seed) {
    random.setSeed(seed);
    filterVoice.setRandomSeedForTesting(seed + 1);
    unisonVoice.setRandomSeedForTesting(seed + 2);
}

void SynthesizerVoice::startNote(const int midiNoteNumber,
                                 const float velocityPrm,
                                 SynthesiserSound* sound,
                                 const int currentPitchWheelPosition) {
    adjustedMidiNote = midiNoteNumber + octave * 12;

    Range<int> midiRange(Constants::LowestMidiNote, Constants::HighestMidiNote);
    if (!NumberUtils::within(adjustedMidiNote, midiRange)) {
        stop(false);
        return;
    }

    flags.playing   = true;
    flags.fadingIn  = true;
    flags.fadingOut = false;

    for (auto& envRasterizer: envRasterizers) {
        envRasterizer->setNoteOn();
    }

    velocity         = velocityPrm;
    attackSamplePos  = 0;
    releaseSamplePos = 0;

    auto& oscPanel = getObj(OscControlPanel);

    speedScale = 1.f / oscPanel.getLengthInSeconds();
    float key = normalizeKey(adjustedMidiNote);

    modMatrix->route(key, ModMatrixPanel::KeyScale, voiceIndex);
    modMatrix->route(1 - velocity, ModMatrixPanel::Velocity, voiceIndex);

    initialiseEnvMeshes();
    pitchWheelMoved(currentPitchWheelPosition);

    speedScale.updateToTarget();
    aftertouchValue.updateToTarget();
    pitchWheelValue.updateToTarget();

    testMeshConditions();

    if (adjustedMidiNote < 0) {
        return;
    }

    currentVoice->initialiseNote(adjustedMidiNote, velocity);
    currentLatencySamples = getCurrentOscillatorLatency();

    getObj(MeshLibrary).updateAllSmoothedParamsToTarget(voiceIndex);
}

void SynthesizerVoice::stopNote(float velocity, bool allowTailOff) {
    if (allowTailOff) {
        if (flags.sustaining) {
            return;
        }

        for (auto& envRasterizer: envRasterizers) {
            envRasterizer->setNoteOff();
        }

        bool haveReleaseCurve = false;
        bool isVolumeStillActive = false;

        for (int i = 0; i < volumeGroup.size(); ++i) {
            EnvRenderContext& rast = volumeGroup[i];
            haveReleaseCurve |= rast.rast.hasReleaseCurve();

            if (MeshLibrary::EnvProps* props = meshLib->getEnvProps(LayerGroups::GroupVolume, rast.layerIndex)) {
                isVolumeStillActive |= props->active;
            }
        }

        if (!haveReleaseCurve || !isVolumeStillActive) {
            if (getDocSetting(Declick)) {
                flags.fadingOut = true;
            } else {
                resetNote();
            }
        }
    } else {
        resetNote();
    }
}

void SynthesizerVoice::renderNextBlock(AudioSampleBuffer& audioBuffer, int startSample, int numSamples) {
    if (numSamples == 0 || (!flags.playing && latencyFillerSamplesLeft == 0)) {
        return;
    }

    blockStartOffset = startSample;
    int originalNumSamples = numSamples;

    if (latencyFillerSamplesLeft > 0) {
        numSamples = jmin(latencyFillerSamplesLeft, numSamples);
    } else if (flags.fadingOut) {
        numSamples = jmin(audioSource->releaseDeclick.size() - releaseSamplePos, numSamples);
    }

    float mappedVelocity = getEffectiveLevel();
    int numChans = audioBuffer.getNumChannels();

    /// buffer prep
    for (int i = 0; i < numChans; ++i) {
        chanMemory[i].ensureSize(numSamples);
        renderBuffer[i] = chanMemory[i].withSize(numSamples);
    }

    renderBuffer.numChannels = numChans;
    StereoBuffer outputBuffer(audioBuffer, startSample, originalNumSamples);

    for (int i = 0; i < numChans; ++i) {
        renderBuffer[i].zero();
    }

    /// latency filling
    if (latencyFillerSamplesLeft > 0) {
        fillRemainingLatencySamples(outputBuffer, numSamples, mappedVelocity);
        return;
    }

    if (!flags.playing) {
        return;
    }

    /// render
    currentVoice->render(renderBuffer);

    /// volume env
    bool renderedVolume = renderVolumeEnvelope(numSamples);

    if (renderedVolume) {
        // TODO needs render graph
        Buffer<float> volume = volumeGroup.envGroup.front().rast.getRenderBuffer().withSize(numSamples);

        renderBuffer.mul(volume);
        renderBuffer.mul(mappedVelocity);
    } else {
        renderBuffer.mul(mappedVelocity);
    }

    /// declick
    if (getDocSetting(Declick)) {
        if (flags.fadingIn) {
            declickAttack();
        } else if (flags.fadingOut) {
            declickRelease();
        }
    }

    for (int i = 0; i < outputBuffer.numChannels; ++i) {
        outputBuffer[i].withSize(numSamples).add(renderBuffer[i]);
    }
}

void SynthesizerVoice::fillRemainingLatencySamples(StereoBuffer& outputBuffer, int numSamples, float mappedVelocity) {
    currentVoice->render(renderBuffer);

    for (int c = 0; c < renderBuffer.numChannels; ++c) {
        outputBuffer[c].withSize(numSamples).addProduct(renderBuffer[c], mappedVelocity);
    }

    latencyFillerSamplesLeft -= numSamples;

    if (latencyFillerSamplesLeft == 0) {
        resetNote();
    }
}

void SynthesizerVoice::aftertouchChanged(const int newValue) {
    double unitValue = newValue / double(127.);

    modMatrix->route(unitValue, ModMatrixPanel::Aftertouch, voiceIndex);
}

void SynthesizerVoice::pitchWheelMoved(const int newValue) {
    const int rangeSemis = getDocSetting(PitchBendRange);
    double semis = 2 * rangeSemis * (newValue / double(0x4000) - 0.5);
    pitchWheelValue = semis;
}

void SynthesizerVoice::controllerMoved(const int controllerNumber, const int newValue) {
    double unsaturatedValue = newValue / double(getConstant(ControllerValueSaturation));

    if (controllerNumber == Synthesizer::SpeedParam) {
        speedScale = unsaturatedValue;
    } else if (controllerNumber == Synthesizer::OctaveParam) {
        octave = (int) (unsaturatedValue);
    }
}

float SynthesizerVoice::normalizeKey(int noteNumber) {
    Range<int> midiRange(Constants::LowestMidiNote, Constants::HighestMidiNote);
    float value = Arithmetic::getUnitValueForNote(noteNumber, midiRange);
    NumberUtils::constrain<float>(value, 0.f, 1.f);

    return value;
}

void SynthesizerVoice::initialiseEnvMeshes() {
    EnvRastGroup* envGroups[] = { &volumeGroup, &pitchGroup, &scratchGroup };

    for (auto& envGroup: envGroups) {
        EnvRastGroup& rastGroup = *envGroup;

        for (int i = 0; i < rastGroup.envGroup.size(); ++i) {
            EnvRenderContext& rast = rastGroup.envGroup[i];
            MeshLibrary::EnvProps* props = meshLib->getEnvProps(rastGroup.layerGroup, rast.layerIndex);
            rast.sampleable = false;

            if (props->active && rast.rast.getCurrentMesh() != nullptr &&
                rast.rast.canRasterizeWaveform()) {
                const bool unchanged = !props->dynamic
                        && rast.noteInputs.update(*rast.rast.getEnvMesh(), rast.rast.getMorphPosition());
                if (!unchanged || !rast.rast.sampler().isSampleable()) {
                    rast.rast.renderWaveformOnly(rast.rast.getCurrentMesh());
                }
                if (props->dynamic) {
                    rast.noteInputs.invalidate();
                }
                rast.sampleable = rast.rast.sampler().isSampleable();
            }
        }
    }

    flags.havePitch = !pitchGroup.envGroup.empty()
            && pitchGroup.envGroup.front().sampleable;

    for (auto& envRasterizer: envRasterizers) {
        envRasterizer->setNoiseSeed(random.nextInt());
        // TODO
        envRasterizer->updateOffsetSeeds(
                1,
                GuideCurvePanel::tableSize,
                Rasterization::GuideCurveSeed::voiceLifecycle((uint32_t) random.nextInt()));
    }
}

void SynthesizerVoice::updateCycleCaches() {
    	// if(currentVoice->getCompositeAlgo() != CycleBasedVoice::Chain)
    	// 	currentVoice->updateCachedCycles();
}

void SynthesizerVoice::initCycleBuffers() {
    filterVoice.initCycleBuffers();
    unisonVoice.initCycleBuffers();
}

int SynthesizerVoice::getCurrentOscillatorLatency() {
    int oscLatency = 0;
    bool isRealtime = true;

  #if PLUGIN_MODE
    isRealtime = ! getObj(PluginProcessor).isNonRealtime();
  #endif

    if (isRealtime && getDocSetting(OversampleFactorRend) > 1 ||
        !isRealtime && getDocSetting(OversampleFactorRend) > 1) {
        oscLatency = currentVoice->getOscillatorLatencySamples();
    }

    if (getDocSetting(ResamplingAlgoRltm) && (flags.haveFilter || flags.haveFFTPhase)) {
        oscLatency += getConstant(ResamplerLatency);
    }

    return oscLatency;
}

int SynthesizerVoice::getRenderOffset() {
    int renderOffset =
            currentVoice->getCompositeAlgo() == CycleBasedVoice::Interpolate &&
            currentVoice->getResamplingAlgo() == Resampling::Sinc
                ? Resampler::historyToWindow(getConstant(ResamplerLatency), 1 / currentVoice->getLastRatio())
                : 0;

    return renderOffset;
}

void SynthesizerVoice::declickAttack() {
    int renderOffset = getRenderOffset();
    int attackSize = audioSource->attackDeclick.size();

    int samplesToCopy = jmin(renderBuffer.left.size() - renderOffset,
                             attackSize - attackSamplePos);

    if (samplesToCopy > 0) {
        for (int i = 0; i < renderBuffer.numChannels; ++i) {
            if (attackSamplePos == 0 && renderOffset > 0) {
                renderBuffer[i].withSize(renderOffset).zero();
            }

            renderBuffer[i].section(renderOffset, samplesToCopy).mul(audioSource->attackDeclick + attackSamplePos);
        }

        attackSamplePos += samplesToCopy;
    }

    if (attackSamplePos >= attackSize) {
        flags.fadingIn = false;
    }
}

void SynthesizerVoice::declickRelease() {
    int samplesToCopy = jmin(renderBuffer.left.size(),
                             audioSource->releaseDeclick.size() - releaseSamplePos);

    if (samplesToCopy > 0) {
        for (int i = 0; i < renderBuffer.numChannels; ++i) {
            renderBuffer[i].withSize(samplesToCopy).mul(audioSource->releaseDeclick + releaseSamplePos);
        }

        releaseSamplePos += samplesToCopy;
    }

    if (releaseSamplePos >= audioSource->releaseDeclick.size()) {
        flags.fadingOut = false;
        resetNote();
    }
}

void SynthesizerVoice::startLatencyFillingOrStopNote() {
    if (currentLatencySamples > 0) {
        latencyFillerSamplesLeft = currentLatencySamples;
        flags.latencyFilling = true;
    } else {
        resetNote();
    }
}

void SynthesizerVoice::resetNote() {
    flags.playing = false;
    flags.looping = false;
    flags.latencyFilling = false;

    adjustedMidiNote = -1;

    clearCurrentNote();
}

bool SynthesizerVoice::renderVolumeEnvelope(int numSamples) {
    speedScale.update(numSamples);

    if (volumeGroup.envGroup.empty()) {
        return false;
    }

    double sampleRate = getSampleRate();
    jassert(sampleRate > 0.0);
    double deltaX = speedScale.getCurrentValue() / jmax(1.0, sampleRate);

    EnvRenderContext& context = volumeGroup.envGroup.front();
    EnvRasterizer& rasterizer = context.rast;
    MeshLibrary::EnvProps* props = meshLib->getEnvProps(LayerGroups::GroupVolume, context.layerIndex);

    if (props == nullptr || !props->active || !context.sampleable) {
        return false;
    }

    const int releaseSamplesRemaining = rasterizer.releaseSamplesRemaining(
            deltaX,
            EnvRasterizer::headUnisonIndex,
            *props,
            1.f);
    bool envelopeStillActive = rasterizer.renderToBuffer(
            numSamples, deltaX, EnvRasterizer::headUnisonIndex, *props, 1.f);
    jassert(rasterizer.getRenderBuffer().size() >= numSamples);

    applyVolumeReleaseDeclick(rasterizer, releaseSamplesRemaining, numSamples);

    if (!envelopeStillActive) {
        resetNote();
    }

    return true;
}

void SynthesizerVoice::applyVolumeReleaseDeclick(
        EnvRasterizer& rasterizer,
        int releaseSamplesRemaining,
        int numSamples) {
    Buffer<float> envelope = rasterizer.getRenderBuffer().withSize(numSamples);
    CycleDsp::VoiceDeclick::applyReleaseTail(
            envelope,
            audioSource->releaseDeclick,
            releaseSamplesRemaining);
}

void SynthesizerVoice::fetchEnvelopeMeshes() {
    envRasterizers.clear();
    auto& guideCurveProvider = getObj(GuideCurvePanel);

    for (int groupIndex = 0; groupIndex < numElementsInArray(envGroups); ++groupIndex) {
        EnvRastGroup& group = *envGroups[groupIndex];
        int size = meshLib->getLayerGroup(group.layerGroup).size();

        int numLocalEnvelopes = 0;
        for (int layerIndex = 0; layerIndex < size; ++layerIndex) {
            if (!meshLib->getEnvProps(group.layerGroup, layerIndex)->global) {
                ++numLocalEnvelopes;
            }
        }

        if (numLocalEnvelopes != group.size()) {
            group.envGroup.clear();
            group.envGroup.reserve(numLocalEnvelopes);

            for (int layerIndex = 0; layerIndex < size; ++layerIndex) {
                MeshLibrary::Layer layer = meshLib->getLayer(group.layerGroup, layerIndex);

                if (!dynamic_cast<MeshLibrary::EnvProps*>(layer.props)->global) {
                    String name = "EnvRasterizer" + String(groupIndex) + "_" + String(layerIndex);
                    group.envGroup.emplace_back(EnvRasterizer(&guideCurveProvider, name), layerIndex);

                    EnvRasterizer& rast = group.envGroup.back().rast;
                    envRasterizers.push_back(&rast);
                    rast.setWantOneSamplePerCycle(true);
                    rast.setLowresCurves(true);
                    rast.setMesh(dynamic_cast<EnvelopeMesh*>(layer.mesh));
                }
            }
        } else {
            for (int i = 0; i < group.size(); ++i) {
                EnvRenderContext& context = group.envGroup[i];
                MeshLibrary::Layer layer = meshLib->getLayer(group.layerGroup, context.layerIndex);
                context.noteInputs.invalidate();
                context.rast.setMesh(dynamic_cast<EnvelopeMesh*>(layer.mesh));
                envRasterizers.push_back(&context.rast);
            }
        }
    }

    // the only envelope group that has one output sample per input sample
    for (int i = 0; i < volumeGroup.size(); ++i) {
        volumeGroup.envGroup[i].rast.setWantOneSamplePerCycle(false);
    }

    for (auto rast: envRasterizers) {
        rast->ensureParamSize(audioSource->getNumUnisonVoices());
        rast->setCalcDepthDimensions(false);
        rast->setToOverrideDim(true);
        if (rast->getCurrentMesh() != nullptr) {
            rast->renderWaveformOnly(rast->getCurrentMesh());
            rast->validateState();
        }
    }
}

void SynthesizerVoice::updateSmoothedParameters(int deltaSamples) {
}

void SynthesizerVoice::enablementChanged() {
    testMeshConditions();

    CycleBasedVoice* oldVoice = currentVoice;

    if (flags.haveFilter || flags.haveFFTPhase) {
        currentVoice = &filterVoice;
    } else {
        currentVoice = &unisonVoice;
    }

    if (currentVoice != oldVoice) {
        bool volumeReleasing = !volumeGroup.envGroup.empty()
                && volumeGroup.envGroup.front().rast.getMode() == EnvRasterizer::Releasing;

        if (flags.playing && !volumeReleasing) {
            currentVoice->stealNoteFrom(oldVoice);
        } else {
            stop(false);
        }
    }
}

void SynthesizerVoice::modulationChanged(float value, const MeshLibrary::GroupLayerPair& layer, int dim) {
    currentVoice->updateValue(layer, dim, value);
}

void SynthesizerVoice::handleSustainPedal(int midiChannel, bool isDown) {
    if (isDown && flags.playing) {
        flags.sustaining = true;
    } else if (!isDown && flags.sustaining) {
        flags.sustaining = false;
        stop(true);
    }
}

float SynthesizerVoice::getEffectiveLevel() {
    float unisonScale = CycleDsp::UnisonCore::voiceLevelScale(unison->getOrder(true));
    //	float subVelocity = getObj(MorphPanel).isCurrentModMappingVelocity() ? 0.7 * velocity + 0.3 * sqrtf(velocity) : velocity;

    return velocity * unisonScale;
}

void SynthesizerVoice::testMeshConditions() {
    Ref surface    = &getObj(Waveform3D);
    Ref spectrum3D = &getObj(Spectrum3D);

    flags.haveFFTPhase = true;
    flags.haveFilter   = true;
    flags.haveTime     = true;

    ScopedLock sl1(surface->getLayerLock());
    ScopedLock sl2(spectrum3D->getLayerLock());

    bool haveAnyValidTimeLayers = meshLib->hasAnyValidLayers(LayerGroups::GroupTime);
    bool haveAnyValidFreqLayers = spectrum3D->haveAnyValidLayers(true, haveAnyValidTimeLayers);
    bool haveAnyValidPhaseLayers = spectrum3D->haveAnyValidLayers(false, haveAnyValidTimeLayers);

    flags.haveFFTPhase  &= haveAnyValidPhaseLayers;
    flags.haveTime      &= haveAnyValidTimeLayers;
    flags.haveFilter    &= haveAnyValidFreqLayers;

    if (!haveAnyValidFreqLayers && !haveAnyValidTimeLayers) {
        stop(false);
    }
}

void SynthesizerVoice::prepNewVoice() {
    unisonVoice.prepNewVoice();
}

void SynthesizerVoice::prepareUnisonVoiceCount(int voiceCount) {
    for (auto* rasterizer : envRasterizers) {
        rasterizer->ensureParamSize(voiceCount);
    }
    filterVoice.prepareUnisonVoiceCount(voiceCount);
    unisonVoice.prepareUnisonVoiceCount(voiceCount);
}

void SynthesizerVoice::prepareVoiceRasterizer() {
    filterVoice.prepareVoiceRasterizer();
    filterVoice.prepareSpectralLayers();
    for (auto* group : envGroups) {
        for (auto& context : group->envGroup) {
            context.noteInputs.prepare(context.rast.getEnvMesh());
        }
    }
    unisonVoice.prepareVoiceRasterizer();
}

void SynthesizerVoice::envGlobalityChanged() {
    fetchEnvelopeMeshes();
}
