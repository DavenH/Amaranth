#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <Util/Arithmetic.h>

#include "VisualDsp.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

void VisualDsp::processThroughEffects(int numColumns, const Preparation& preparation) {
    if (getSetting(ViewStage) < ViewStages::PostFX || getSetting(DrawWave)) {
        return;
    }

    checkEffectsColumns(numColumns);

    auto& synth = getObj(SynthAudioSource);
    Waveshaper& waveshaper  = synth.getWaveshaper();
    IrModeller& tubeModel   = synth.getIrModeller();
    Equalizer& equalizer    = synth.getEqualizer();

    bool haveWaveshaper     = waveshaper.isEnabled();
    bool haveIrModeller     = tubeModel.willBeEnabled();
    bool haveEqualizer      = equalizer.isEnabled();
    bool haveUnison         = unison->isEnabled() && unison->getOrder(false) > 1;
    float volumeScale       = getObj(SynthAudioSource).getOutputGain();

    for (auto & postFXCol : postFXCols) {
        postFXCol.latency = 0;
    }

    ScopedLock sl(fxColumnLock);

    if (haveWaveshaper) {
        waveshaper.clearGraphicDelayLine();

        int latency = waveshaper.doesGraphicOversample() ? waveshaper.getLatencySamples() : 0;

        for (auto& col: postFXCols) {
            waveshaper.processVertexBuffer(col);

            col.latency += latency;
        }
    }

    if (haveIrModeller) {
        tubeModel.clearGraphicOverlaps();

        int currSize = postFXCols.front().size();
        int lastSize = currSize;

        tubeModel.updateGraphicConvState(currSize, false);

        for (auto& col: postFXCols) {
            currSize = col.size();
            if (currSize != lastSize) {
                tubeModel.updateGraphicConvState(currSize, false);
            }

            tubeModel.processVertexBuffer(col);

            lastSize = currSize;
        }
    }

    if (haveEqualizer) {
        equalizer.clearGraphicBuffer();

        for (const auto& postFXCol: postFXCols) {
            equalizer.processVertexBuffer(postFXCol);
        }
    }

    postFXArray.mul(volumeScale);

    if (!haveWaveshaper && !haveIrModeller && !haveUnison && !haveEqualizer) {
        // prefXcols are copied in checkColumns()

        copyArrayOrParts(fftPreFXCols, fftPostFXCols);
        copyArrayOrParts(phasePreFXCols, phasePostFXCols);

        int tension = getConstant(AmpTensionScale);

        // need to first unmap amplitudes to apply volume scaling appropriately
        for (auto& fftPostFXCol: fftPostFXCols) {
            Arithmetic::applyInvLogMapping(fftPostFXCol, tension);
            fftPostFXCol.mul(volumeScale);
            Arithmetic::applyLogMapping(fftPostFXCol, tension);
        }
    } else {
        int numHarmonics;

        ScopedAlloc<float> mem(postFXCols.front().size());
        Buffer moveBuffer(mem);

        for (int i = 0; i < (int) postFXCols.size(); ++i) {
            Column& col     = postFXCols[i];
            numHarmonics    = fftPostFXCols[i].size();
            int sizeIndex   = sizeToIndex[col.size()];
            Transform& fft  = ffts[sizeIndex];

            col.latency &= (col.size() - 1);
            if (col.latency > 0) {
                col.withPhase(col.latency, moveBuffer);
                col.latency = 0;
            }

            fft.forward(col);

            // undenormalize
            Buffer<float> magBuf(fft.getMagnitudes(), numHarmonics);
            magBuf.add(1e-11f);

            Arithmetic::applyLogMapping(magBuf, getConstant(AmpTensionScale));

            magBuf.copyTo(fftPostFXCols[i]);
            fft.getPhases().copyTo(phasePostFXCols[i]);
        }

        phasePostFXArray.add((float) M_PI_2);
    }

    if (getSetting(CurrentMorphAxis) == Vertex::Time) {
        unwrapPhaseColumns(phasePostFXCols, preparation);
    } else {
        phasePostFXArray.mul((float) M_1_PI * 0.5f).add(0.5f);
    }
}

bool VisualDsp::areAnyFXActive() {
    bool active = false;

    auto& synth = getObj(SynthAudioSource);
    active |= synth.getWaveshaper().isEnabled();
    active |= synth.getIrModeller().willBeEnabled();
    active |= synth.getEqualizer().isEnabled();
    active |= unison->getOrder(false) > 1;

    return active;
}
