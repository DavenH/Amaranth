#include <cstdlib>

#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Audio/WavePeriodFolding.h>
#include <Audio/WavePeriodSpectrum.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Definitions.h>
#include <Util/Arithmetic.h>
#include <Util/NumberUtils.h>

#include "VisualDsp.h"
#include "../App/CycleMorphDocument.h"
#include "../Util/CycleEnums.h"

namespace {
bool shouldLogWavePeriodMapping() {
    static bool shouldLog = std::getenv("CYCLE_LOG_WAVE_PERIOD_MAPPING") != nullptr;
    return shouldLog;
}
}

void VisualDsp::calcWaveSpectrogram(int numColumns, const Preparation& preparation) {
    PitchedSample* wav = getObj(Multisample).getCurrentSample();

    if (wav == nullptr || wav->periods.empty()) {
        return;
    }

    int numHarmonics, nextPow2;
    int midiNote      = wav->fundNote;
    bool wrapCycles   = getSetting(WrapWaveCycles) == 1;
    bool interpCycles = getSetting(InterpWaveCycles) == 1;

    getNumHarmonicsAndNextPower(numHarmonics, nextPow2, midiNote);

    ScopedLock envLock(envColumnLock);
    ScopedLock fftLock(fftColumnLock);

    ResizeParams envParams(numColumns, &waveTimeArray, &waveTimeCols, nullptr, nullptr, nullptr, nullptr, nullptr);
    envParams.setExtraParams(nextPow2, -1, midiNote, false);
    resizeArrays(envParams);

    ResizeParams fftParams(numColumns, nullptr, nullptr, &waveFFTArray, &waveFFTCols,
                           &wavePhaseArray, &wavePhaseCols, nullptr);
    fftParams.setExtraParams(-1, numHarmonics, midiNote, false);
    resizeArrays(fftParams);

    waveTimeArray.zero();
    waveFFTArray.zero();
    wavePhaseArray.zero();

    if (wav->periods.size() < 3) {
        return;
    }

    const int longestSample = getObj(Multisample).getGreatestLengthSeconds() * wav->samplerate;
    const double pan = getObj(CycleMorphDocument).pan();
    WavePeriodFolding::render(*wav, waveTimeCols, longestSample,
            wrapCycles, interpCycles, pan, shouldLogWavePeriodMapping());

    int sizeIndex = sizeToIndex[nextPow2];
    Transform& fft = ffts[sizeIndex];

    WavePeriodSpectrum::render(fft, waveTimeCols, waveFFTCols, &wavePhaseCols);
    for (int i = 0; i < numColumns; ++i) {
        auto magnitude = waveFFTCols[i];
        auto phase = wavePhaseCols[i];
        Arithmetic::applyLogMapping(magnitude, getConstant(AmpTensionScale));
        magnitude.threshGT(1.f);
        magnitude[numHarmonics - 1] = 0.f;
        phase.add(MathConstants<float>::halfPi);
        phase[numHarmonics - 1] = 0.f;
    }

    if(getSetting(CurrentMorphAxis) == Vertex::Time) {
        unwrapPhaseColumns(wavePhaseCols, preparation);
    } else {
        wavePhaseArray.mul((float) M_1_PI * 0.5f).add(0.5f);
    }
}

void VisualDsp::trackWavePhaseEnvelope() {
    vector<Vertex2> path;
    int length = phasePreFXCols.size();

    if (length == 0) {
        return;
    }

    const int harmonicsToAverage = 1;
    ScopedAlloc<Float32> averagingKernel(harmonicsToAverage);
    ScopedAlloc<Float32> tempPhases(harmonicsToAverage);
    ScopedAlloc<Float32> averagePhase(length);
    ScopedAlloc<Float32> phaseWhole(length);
    ScopedAlloc<Float32> phaseFraction(length);

    averagingKernel.ramp(1.f, 1.f).divCRev(1.f);
    averagingKernel.mul(1.f / averagingKernel.sum());

    for (int i = 0; i < length; ++i) {
        Buffer<Float32> phaseColumn(phasePreFXCols[i], harmonicsToAverage);

        phaseColumn.copyTo(tempPhases);
        tempPhases.sub(0.5f).mul(-1.f);
        averagePhase[i] = tempPhases.dot(averagingKernel);
    }

    averagePhase.add(1000.f);
    VecOps::splitFrac(Buffer<Float32>(averagePhase), Buffer<Float32>(phaseWhole), Buffer<Float32>(phaseFraction));

    bool didSplit;

    for (int i = 0; i < length; ++i) {
        didSplit = i > 0 && phaseWhole[i - 1] != phaseWhole[i];

        if (didSplit) {
            float x = phasePreFXCols[i].x - 0.001f;
            path.emplace_back(x, phaseFraction[i - 1]);

            x += 0.002f;
            path.emplace_back(Vertex2(x, phaseFraction[i]));
        } else {
            path.emplace_back(Vertex2(phasePreFXCols[i].x, phaseFraction[i]));
        }
    }

//  getObj(AutoModeller).reducePath<Vertex2>(path);

    EnvelopeMesh* wavePhase = getObj(MeshLibrary).getCurrentEnvMesh(LayerGroups::GroupOscPhase);
    wavePhase->destroy();

    for (int i = 0; i < (int) path.size(); ++i) {
        Vertex lowPole(0.f, path[i].x, path[i].y, 0.f, 0.f);
        Vertex highPole(lowPole);
        highPole.values[Vertex::Time] = 1.f;

        auto* cube = new VertCube(wavePhase);
        wavePhase->addCube(cube);

        for (int j = 0; j < VertCube::numVerts; ++j) {
            bool timePole;
            bool redPole;
            bool bluePole;
            VertCube::getPoles(j, timePole, redPole, bluePole);

            Vertex* vertex = cube->getVertex(j);
            *vertex = timePole ? highPole : lowPole;
            vertex->values[Vertex::Red] = redPole ? 1.f : 0.f;
            vertex->values[Vertex::Blue] = bluePole ? 1.f : 0.f;
        }

        float sharpness = 0.3f;
        if (i > 0 && path[i].x - path[i - 1].x < 0.003f) {
            sharpness = 1.f;
        }

        for (int j = 0; j < VertCube::numVerts; ++j) {
            cube->getVertex(j)->values[Vertex::Curve] = sharpness;
        }
    }

}
