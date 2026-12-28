#include <Algo/Resampling.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/PathRepo.h>
#include <Definitions.h>
#include <Util/Arithmetic.h>
#include <Util/Util.h>

#include "VisualDsp.h"
#include "../App/CycleMorphDocument.h"
#include "../App/EnvRasterizerServices.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

namespace {
const char* envGroupName(int envGroup) {
    switch (envGroup) {
        case LayerGroups::GroupVolume: return "volume";
        case LayerGroups::GroupPitch: return "pitch";
        case LayerGroups::GroupScratch: return "scratch";
        case LayerGroups::GroupWavePitch: return "wavePitch";
        default: return "unknown";
    }
}
}

void VisualDsp::rasterizeEnv(Buffer<Float32> env,
                             Buffer<Float32> zoomArray,
                             int layerGroup,
                             EnvRasterizer& rasterizer,
                             bool doRestore,
                             MeshLibrary::EnvProps* propsOverride) {
    MeshLibrary::EnvProps* props = propsOverride != nullptr ? propsOverride
                                                            : meshLib->getCurrentEnvProps(layerGroup);

    if (props == nullptr) {
        return;
    }

    // This instance prepares graphics; audio consumers advance their own morph smoothing.
    rasterizer.getMorphPosition().updateToTarget();

    int dim = getSetting(CurrentMorphAxis);
    bool isScratchGroup = layerGroup == LayerGroups::GroupScratch;
    bool isPitchGroup = layerGroup == LayerGroups::GroupPitch;

    if (dim == Vertex::Time) {
        if (props->active) {
            // degrade curve for surface rendering (accuracy not important)
            const uint32_t stableSeed = 0x454e5600u + (uint32_t) layerGroup;
            rasterizer.updateOffsetSeeds(
                    getObj(MeshLibrary).getLayerGroup(layerGroup).size(),
                    GuideCurveProvider::tableSize,
                    Rasterization::GuideCurveSeed::visualization(stableSeed));
            rasterizer.setNoiseSeed((int) (stableSeed % GuideCurveProvider::tableSize));
            rasterizer.setLowresCurves(!isScratchGroup);
            rasterizer.setCalcDepthDimensions(false);
            rasterizer.setMode(EnvRasterizer::NormalState);
            rasterizer.updateWaveform();

            if (rasterizer.sampler().isSampleable()) {
                double delta = 1 / float(env.size());

                float tempoScale = 1.0; // TODO
                rasterizer.resetGraphicParams();
                rasterizer.renderToBuffer(env.size(), delta, EnvRasterizer::graphicIndex, *props, tempoScale);

                jassert(rasterizer.getRenderBuffer().size() == env.size());

                rasterizer.getRenderBuffer().copyTo(env);
                env.clip(0, 1);
            }
        } else {
            if (isScratchGroup) {
                zoomArray.copyTo(env);
            } else {
                env.set(isPitchGroup ? 0.5f : 1.f);
            }
        }

        // restore curve for viewing. TODO, Why share state? Envelope2D can own a rasterizer
        if (doRestore) {
            rasterizer.setMode(EnvRasterizer::NormalState);
            rasterizer.setLowresCurves(false);
            rasterizer.setCalcDepthDimensions(true);
            rasterizer.update(Update);
        }
    } else { // we are calculating envelopes across a
        float time = getObj(CycleMorphDocument).getValue(Vertex::Time);

        if (props->active) {
            MorphPosition& p = rasterizer.getMorphPosition();
            const SmoothedParameter originalPos = p[dim];

            rasterizer.setLowresCurves(true);
            rasterizer.setCalcDepthDimensions(false);
            rasterizer.setMode(EnvRasterizer::NormalState);

            int index = 0;
            for (int i = 0; i < env.size(); ++i) {
                p[dim].setValueDirect(zoomArray[i]);
                rasterizer.updateWaveform();

                auto sampler = rasterizer.sampler();
                env[i] = sampler.isSampleableAt(time) ?
                         sampler.sampleAt(time, index) : zoomArray[i];
            }

            env.clip(0, 1);

            // reset the rasterizer
            p[dim] = originalPos;

            if (doRestore) {
                rasterizer.setLowresCurves(false);
                rasterizer.setCalcDepthDimensions(true);
                rasterizer.update(Update);
            }
        }
    }
}

void VisualDsp::rasterizeAllEnvs(int numColumns) {
    if (numColumns < 1) {
        return;
    }

    zoomProgress.resize(numColumns);
    zoomProgress.ramp();

    int types[] = { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch };

    for (int type: types) {
        rasterizeEnv(type, numColumns);
    }
}

void VisualDsp::rasterizeEnv(int envEnum, int numColumns) {
//  dout << "Rasterizing envelope " << envEnum << " with size: " << numColumns << "\n";

    if (envEnum == LayerGroups::GroupWavePitch) {
        DBG("VisualDsp::rasterizeEnv skipping wavePitch");
        return;
    }

    auto logRasterizerState = [envEnum](const char* context, EnvRasterizer& rast) {
        auto snapshot = rast.snapshotView();
        const auto& icpts = snapshot.intercepts();
        Mesh* mesh = rast.getCurrentMesh();
        DBG(String::formatted("VisualDsp::rasterizeEnv %s env=%s(%d) rast=%p mesh=%p cubesEnough=%d icpts=%d sampleable=%d",
                              context,
                              envGroupName(envEnum),
                              envEnum,
                              &rast,
                              mesh,
                              mesh != nullptr ? (rast.canRasterizeWaveform() ? 1 : 0) : -1,
                              (int) icpts.size(),
                              rast.sampler().isSampleable() ? 1 : 0));
    };

    EnvRasterizer* rast;

    if (envEnum == LayerGroups::GroupVolume) {
        logRasterizerState("consume-volume-before", getObj(EnvVolumeRast).get());
        volumeEnv.resize(numColumns);
        rasterizeEnv(
            volumeEnv,
            zoomProgress,
            LayerGroups::GroupVolume,
            getObj(EnvVolumeRast).get()
        );
        MeshLibrary::EnvProps* volumeProps = meshLib->getCurrentEnvProps(LayerGroups::GroupVolume);

        if (volumeProps->logarithmic) {
            Arithmetic::applyInvLogMapping(volumeEnv, 30);
        }
    } else if (envEnum == LayerGroups::GroupPitch) {
        rast = &getObj(EnvPitchRast).get();
        logRasterizerState("prepare-pitch-before-inline", *rast);

        if (rast->getCurrentMesh() == nullptr) {
            DBG("VisualDsp::rasterizeEnv pitch rasterizer has no mesh bound");
            return;
        }

        // calculates graphic curve (update() makes a copy)
        rast->setNoteOn();
        rast->updateOffsetSeeds(
                1,
                GuideCurveProvider::tableSize,
                Rasterization::GuideCurveSeed::visualization(0x50495443u));
        rast->setWantOneSamplePerCycle(false);
        rast->setCalcDepthDimensions(true);
        rast->setDecoupleComponentDfrm(false);
        rast->setLowresCurves(false);
        rast->update(Update);
        logRasterizerState("prepare-pitch-after-inline", *rast);
    } else if (envEnum == LayerGroups::GroupScratch) {
        rast = &getObj(EnvScratchRast).get();
        logRasterizerState("prepare-scratch-before-inline", *rast);

        auto& meshLib = getObj(MeshLibrary);
        MeshLibrary::LayerGroup& scratchGroup = meshLib.getLayerGroup(LayerGroups::GroupScratch);

        int numScratchLayers = scratchGroup.size();
        scratchEnv.ensureSize(numScratchLayers * numColumns);
        ScopedLock sl(graphicEnvLock);

        scratchEnvPanel.ensureSize(numScratchLayers * scratchPanelResolution);

        for (int i = 0; i < numScratchLayers; ++i) {
            rast->setMesh(dynamic_cast<EnvelopeMesh*>(scratchGroup.layers[i].mesh));

            rasterizeEnv(
                scratchEnv.section(i * numColumns, numColumns),
                zoomProgress,
                LayerGroups::GroupScratch,
                *rast,
                false,
                meshLib.getEnvProps(LayerGroups::GroupScratch, i)
            );
        }

        // rasterize the current env last to preserve state
        rast->setMesh(meshLib.getCurrentEnvMesh(LayerGroups::GroupScratch));
        rasterizeEnv(
            scratchEnv.section(scratchGroup.current * numColumns, numColumns),
            zoomProgress,
            LayerGroups::GroupScratch,
            *rast,
            true,
            meshLib.getEnvProps(LayerGroups::GroupScratch, scratchGroup.current)
        );
        logRasterizerState("prepare-scratch-after-inline", *rast);

        for (int i = 0; i < numScratchLayers; ++i) {
            Resampling::linResample(
                scratchEnv.section(i * numColumns, numColumns),
                scratchEnvPanel.section(i * scratchPanelResolution, scratchPanelResolution)
            );
        }

        if (paths != nullptr) {
            paths->setScratchContexts(
                scratchEnv.withSize(numScratchLayers * numColumns),
                scratchEnvPanel.withSize(numScratchLayers * scratchPanelResolution),
                numScratchLayers,
                numColumns,
                scratchPanelResolution
            );
        }

        updateScratchContexts(numColumns);
    }
}

void VisualDsp::updateScratchContexts(int numColumns) {
    ScopedLock sl(graphicEnvLock);
    scratchContexts.clear();

    int numScratchLayers = meshLib->getLayerGroup(LayerGroups::GroupScratch).size();

    for (int i = 0; i < numScratchLayers; ++i) {
        ScratchContext context;

        context.gridBuffer = scratchEnv.section(i * numColumns, numColumns);
        context.panelBuffer = scratchEnvPanel.section(i * scratchPanelResolution, scratchPanelResolution);
        Buffer<float>& buf = context.gridBuffer;

        if (buf.size() < 2) {
            continue;
        }

        bool isAscending = buf[0] < buf[1];
        bool wasAscending = isAscending;

        ScratchInflection first;
        first.startIndex = 0;
        context.inflections.push_back(first);

        for (int j = 0; j < buf.size() - 1; ++j) {
            isAscending = buf[j + 1] > buf[j];

            if (Util::assignAndWereDifferent(wasAscending, isAscending)) {
                ScratchInflection inflection;
                inflection.startIndex = j;

                context.inflections.push_back(inflection);
            }
        }

        if (context.inflections.back().startIndex < buf.size() - 1) {
            ScratchInflection last;
            last.startIndex = buf.size() - 1;
            context.inflections.push_back(last);
        }

        for (int j = 0; j < (int) context.inflections.size() - 1; ++j) {
            ScratchInflection& curr = context.inflections[j];

            int idxA = curr.startIndex;
            int idxB = context.inflections[j + 1].startIndex;

            curr.range = Range(buf[idxA], buf[idxB]);
        }

        scratchContexts.push_back(context);
    }
}

bool VisualDsp::getScratchTimeForLayer(MeshLibrary::Properties* props,
                                       int sampleIndex,
                                       float fallback,
                                       float& scratchTime) {
    scratchTime = fallback;

    if (props == nullptr || props->scratchChan == CommonEnums::Null) {
        return false;
    }

    if (!isPositiveAndBelow(props->scratchChan, (int) scratchContexts.size())) {
        return false;
    }

    MeshLibrary::EnvProps* scratchProps = meshLib->getEnvProps(LayerGroups::GroupScratch, props->scratchChan);
    EnvelopeMesh* scratchMesh = meshLib->getEnvMesh(LayerGroups::GroupScratch, props->scratchChan);

    if (scratchProps == nullptr || scratchMesh == nullptr || !scratchProps->active ||
        !scratchMesh->hasEnoughCubesForCrossSection()) {
        return false;
    }

    Buffer<float> scratchBuffer = scratchContexts[props->scratchChan].gridBuffer;

    if (!isPositiveAndBelow(sampleIndex, scratchBuffer.size())) {
        return false;
    }

    scratchTime = scratchBuffer[sampleIndex];
    return true;
}

void VisualDsp::processThroughEnvelopes(int numColumns, const Preparation& preparation) {
    checkEnvelopeColumns(numColumns);

    // do not clear postEnvCols becase it's used as dest time array in
    // spectrogram calculation
    if (preEnvCols.empty() || postEnvCols.empty()) {
        return;
    }

    int stage = getSetting(ViewStage);
    ScopedAlloc<Float32> phaseMoveMem(postEnvCols.front().size());
    Buffer phaseMoveBuffer(phaseMoveMem);

    // volume changes appear as if it occurred after all processing
    bool areBeforeFX = stage < ViewStages::PostFX;

    // we want to include the fft stuff in the unison if it exists
    bool haveUnison = stage >= ViewStages::PostFX && unison->getOrder(false) > 1
            && ! (getSetting(FilterEnabled) || getSetting(PhaseEnabled));

    int reductionFactor = getSetting(ReductionFactor);
    int envInc = preparation.reduced[EnvStage] ? reductionFactor : 1;

    // volume needs to appear to be applied at the end of the signal chain
    if (meshLib->getCurrentEnvProps(LayerGroups::GroupVolume)->active) {
        // sample the attack part of the volume envelope with intra-column resolution
//      int intraRastEnd = Arithmetic::binarySearch(getConstant(intraColumnEnvAttackThresh), zoomProgress);

        // FIXME
//      if (getObj(EnvVolumeRast).getMode() != EnvRasterizer::ReleaseMode)
//      {
//          float volumeScale = 1.f; //getObj(OscControlPanel).getValue(OscControlPanel::VolumeSlider);
//          if (intraRastEnd > 0)
//          {
//              ScopedAlloc<Float32> envBuffer(nextPow2);
//              float delta = (zoomProgress[1] - zoomProgress[0]) / float(nextPow2);
//
//              for (int i = 0; i < intraRastEnd; ++i)
//              {
//                  jassert(postEnvCols[i].size() == nextPow2);
//                  getObj(EnvVolumeRast).sampleWithInterval(delta, envBuffer,
//                                                                  envBuffer.size(), zoomProgress[0]);
//
//                  ippsMulC_32f(envBuffer, volumeScale, postEnvCols[i], nextPow2);
//              }
//          }
//
//          for (int colIdx = intraRastEnd; colIdx < numColumns; ++colIdx)
//              ippsMulC_32f_I(volumeEnv[colIdx], postEnvCols[colIdx], postEnvCols[colIdx].size());
//      }
//      else
        {
            float volumeScale = areBeforeFX ? getObj(SynthAudioSource).getOutputGain() : 1;
            int start = 0;

            auto& volRast = getObj(EnvVolumeRast).get();

            auto sampler = volRast.sampler();
            if (sampler.isSampleable() && getSetting(CurrentMorphAxis) == Vertex::Time) {
                int size = postEnvCols[0].size();
                double delta = 1 / (double) volumeEnv.size() / double(size);
                sampler.sampleWithInterval(phaseMoveBuffer, delta, 0.);

                phaseMoveBuffer.mul(volumeScale);
                postEnvCols[0].mul(phaseMoveBuffer);
                start = 1;
            }

            for (int colIdx = start; colIdx < numColumns; ++colIdx) {
                int idx = envInc * colIdx;
                float envScale = idx >= volumeEnv.size() ? volumeEnv.back() : volumeEnv[idx];

                postEnvCols[colIdx].mul(volumeScale * envScale);
            }
        }
    } else {
        float volumeScale = areBeforeFX ? getObj(SynthAudioSource).getOutputGain() : 1;

        for (int colIdx = 0; colIdx < numColumns; ++colIdx) {
            postEnvCols[colIdx].mul(volumeScale);
        }
    }

    if (stage == ViewStages::PostEnvelopes) {
        processFrequency(postEnvCols, false);
    }

    logColumnsNaNOnce("processThroughEnvelopes output postEnvCols", postEnvCols);
}

const ScratchContext& VisualDsp::getScratchContext(int scratchChannel) {
    if (scratchChannel == CommonEnums::Null || scratchChannel >= (int) scratchContexts.size()) {
        return defaultScratchContext;
    }

    return scratchContexts[scratchChannel];
}

float VisualDsp::getScratchPosition(int scratchChannel) {
    return getScratchPosition(scratchChannel, getObj(CycleMorphDocument).getValue(getSetting(CurrentMorphAxis)));
}

float VisualDsp::getScratchPosition(int scratchChannel, float unitPos) {
    const ScratchContext& context = getScratchContext(scratchChannel);
    Buffer<float> buffer = context.gridBuffer;

    if (buffer.empty() || scratchChannel == CommonEnums::Null) {
        return unitPos;
    }

    EnvelopeMesh* scratchMesh = meshLib->getEnvMesh(LayerGroups::GroupScratch, scratchChannel);

    if (scratchChannel >= (int) scratchContexts.size()) {
        return unitPos;
    }

    jassert(scratchChannel < (int) scratchContexts.size());

    MeshLibrary::Properties* props = meshLib->getEnvProps(LayerGroups::GroupScratch, scratchChannel);
    bool haveScratch = props->active && scratchMesh->hasEnoughCubesForCrossSection();
    return haveScratch ? Resampling::lerpC(buffer, unitPos) : unitPos;
}
