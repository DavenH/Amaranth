#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <Util/LogRegions.h>
#include <Util/NumberUtils.h>

#include "VisualDsp.h"
#include "../App/CycleMorphDocument.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

bool VisualDsp::logColumnNaNOnce(const char* label, const Column& column, int col) {
  #if JUCE_DEBUG
    static StringArray loggedLabels;

    for (int row = 0; row < column.size(); ++row) {
        float value = column[row];

        if (value != value) {
            if (!loggedLabels.contains(label)) {
                loggedLabels.add(label);
                DBG("VisualDsp column contains NaN"
                    + String(" label=") + label
                    + " col=" + String(col)
                    + " row=" + String(row)
                    + " rows=" + String(column.size())
                    + " midiKey=" + String(column.midiKey)
                    + " x=" + String(column.x, 6));
            }

            jassertfalse;
            return true;
        }
    }

    return false;
  #else
    juce::ignoreUnused(label, column, col);
    return false;
  #endif
}

bool VisualDsp::logColumnsNaNOnce(const char* label, const vector<Column>& columns) {
  #if JUCE_DEBUG
    for (int col = 0; col < (int) columns.size(); ++col) {
        if (logColumnNaNOnce(label, columns[col], col)) {
            return true;
        }
    }

    return false;
  #else
    juce::ignoreUnused(label, columns);
    return false;
  #endif
}

VisualDsp::VisualDsp(SingletonRepo* repo, PathRepo* paths, int scratchPanelResolution) :
        SingletonAccessor      (repo, "VisualDsp")
    ,   scratchPanelResolution (scratchPanelResolution)
    ,   scratchEnvPanel        (scratchPanelResolution)
    ,   paths                  (paths) {

    for (int fftOrderIdx = 0; fftOrderIdx < numFFTOrders; ++fftOrderIdx) {
        int size = 8 << fftOrderIdx;
        sizeToIndex[size] = fftOrderIdx;
        ffts[fftOrderIdx].allocate(size, Transform::DivFwdByN, true);
        ffts[fftOrderIdx].setRemovesOffset(true);
    }
}

void VisualDsp::init() {
    spectRasterizer  = &getObj(SpectRasterizer);
    phaseRasterizer  = &getObj(PhaseRasterizer);
    timeRasterizer   = &getObj(TimeRasterizer);
    unison           = &getObj(SynthAudioSource).getUnison();
    meshLib          = &getObj(MeshLibrary);
    oscillatorLayers = &getObj(OscillatorLayerState);
}

void VisualDsp::prepareStage(StageType stage, const Preparation& preparation,
                             const GraphicPreparationObservation::Handle& observation) {
    auto observed = observation;
    if (observed) {
        observed.facts.numericStage = stage;
        observed.facts.width = preparation.surfaceWidthPixels;
        observed.facts.detailMask = 0;
        for (std::size_t index = 0; index < preparation.reduced.size(); ++index) {
            observed.facts.detailMask |= preparation.reduced[index] ? std::uint8_t(1u << index) : 0;
        }
    }
    const GraphicPreparationObservation::Span span(observed, GraphicPreparationObservation::Phase::Stage);
    int reductionFactor = getSetting(ReductionFactor);
    int increment = preparation.reduced[stage] ? reductionFactor : 1;
    int numColumns = preparation.surfaceWidthPixels / increment;

    jassert(numColumns > 0);

    bool drawWave = getSetting(DrawWave) == 1;
    bool waveLoaded = getSetting(WaveLoaded) == 1;

    switch (stage) {
        case TimeStage:
            calcTimeDomain(numColumns, preparation);
            break;
        case EnvStage:
            processThroughEnvelopes(numColumns, preparation);
            break;
        case FFTStage:
            if (drawWave) {
                if (waveLoaded) {
                    calcWaveSpectrogram(numColumns, preparation);
                }
            } else {
                calcSpectrogram(numColumns, preparation);
            }
            break;
        case FXStage:
            processThroughEffects(numColumns, preparation);
            break;
    }
}

CriticalSection& VisualDsp::getCalculationLock() {
    return calculationLock;
}

void VisualDsp::copyArrayOrParts(
        const vector<Column>& srcColumns,
        vector<Column>& destColumns) {
    int numDstColumns = destColumns.size();
    int numSrcColumns = srcColumns.size();

    if (numSrcColumns == 0 || numDstColumns == 0) {
        return;
    }

    int minLength = jmin(numDstColumns, numSrcColumns);
    int srcColInc = (int) (numSrcColumns / double(minLength) + 0.5);
    int dstColInc = (int) (numDstColumns / double(minLength) + 0.5);

    for (int i = 0, dstColIdx = 0, srcColIdx = 0;
         i < minLength; ++i, dstColIdx += dstColInc, srcColIdx += srcColInc) {
        NumberUtils::constrain(srcColIdx, 0, numSrcColumns - 1);
        NumberUtils::constrain(dstColIdx, 0, numDstColumns - 1);

        const Column& source = srcColumns[srcColIdx];
        Column& dest = destColumns[dstColIdx];

        if (source.size() != dest.size()) {
            float sizeRatio = source.size() / float(dest.size());
            int intRatio = roundToInt(sizeRatio);
            bool isCloseDivisor = fabsf(sizeRatio - (float) intRatio) < 0.00001f;

            if (isCloseDivisor) {
                if (source.size() > dest.size()) {
                    dest.downsampleFrom(source, intRatio);
                } else {
                    dest.upsampleFrom(source, intRatio);
                }
            } else {
                source.copyTo(dest);
            }
        } else {
            source.copyTo(dest);
        }
    }
}

int VisualDsp::columnIndex(float position, std::size_t count) {
    return jmin(static_cast<int>(count) - 1, int(position * (count - 0.5)));
}

Buffer<float> VisualDsp::getFreqColumn(float position, bool isMags) {
    bool postFX = getSetting(ViewStage) >= ViewStages::PostFX;

    vector<Column>& cols = isMags
            ? (getSetting(DrawWave) ? waveFFTCols : (!postFX ? fftPreFXCols : fftPostFXCols))
            : (getSetting(DrawWave) ? wavePhaseCols : (!postFX ? phasePreFXCols : phasePostFXCols));

    int index = columnIndex(position, cols.size());

    if (index < 0) {
        return {};
    }

    jassert(isPositiveAndBelow(index, (int) cols.size()));

    return cols[index];
}

const vector<Column>& VisualDsp::getFreqColumns() {
    bool postFX = getSetting(ViewStage) >= ViewStages::PostFX;

    if (getSetting(DrawWave)) {
        return getSetting(MagnitudeDrawMode) ? waveFFTCols : wavePhaseCols;
    }

    if (postFX) {
        return getSetting(MagnitudeDrawMode) ? fftPostFXCols : phasePostFXCols;
    }
    return getSetting(MagnitudeDrawMode) ? fftPreFXCols : phasePreFXCols;
}

const vector<Column>& VisualDsp::getTimeColumns() {
    int stage = getSetting(ViewStage);

    if (getSetting(DrawWave)) {
        return waveTimeCols;
    }

    if (stage == ViewStages::PostFX) {
        return postFXCols;
    }
    if (stage == ViewStages::PreProcessing) {
        return preEnvCols;
    }

    return postEnvCols;
}

Buffer<Float32> VisualDsp::getTimeArray() {
    int stage = getSetting(ViewStage);

    if (getSetting(DrawWave)) {
        return waveTimeArray;
    }

    return stage == ViewStages::PostFX ?
            postFXArray : stage == ViewStages::PreProcessing ?
            preEnvArray : postEnvArray;
}

Buffer<Float32> VisualDsp::getFreqArray() {
    bool postFX = getSetting(ViewStage) >= ViewStages::PostFX;

    if (getSetting(DrawWave)) {
        return getSetting(MagnitudeDrawMode) ? waveFFTArray : wavePhaseArray;
    }

    return getSetting(MagnitudeDrawMode)
               ? (postFX ? fftPostFXArray : fftPreFXArray)
               : (postFX ? phasePostFXArray : phasePreFXArray);
}

void VisualDsp::reset() {
    destroyArrays();

    timeRasterizer->reset();
    spectRasterizer->reset();
    phaseRasterizer->reset();
}

void VisualDsp::destroyArrays() {
    ScopedLock sl1(timeColumnLock);
    ScopedLock sl2(envColumnLock);
    ScopedLock sl3(fftColumnLock);
    ScopedLock sl4(fxColumnLock);

    fftPreFXArray   .clear();
    fftPostFXArray  .clear();
    postEnvArray    .clear();
    postFXArray     .clear();
    phasePreFXArray .clear();
    phasePostFXArray.clear();
    preEnvArray     .clear();
    waveTimeArray   .clear();
    waveFFTArray    .clear();
    wavePhaseArray  .clear();

    preEnvCols      .clear();
    postEnvCols     .clear();
    postFXCols      .clear();
    fftPreFXCols    .clear();
    fftPostFXCols   .clear();
    phasePreFXCols  .clear();
    phasePostFXCols .clear();
    waveTimeCols    .clear();
    waveFFTCols     .clear();
    wavePhaseCols   .clear();
}

void VisualDsp::checkTimeColumns(int numColumns) {
    ScopedLock sl(timeColumnLock);

    ResizeParams params(numColumns, &preEnvArray, &preEnvCols, nullptr, nullptr, nullptr, nullptr, nullptr);
    resizeArrays(params);
}

void VisualDsp::checkEnvelopeColumns(int numColumns) {
    ScopedLock sl(envColumnLock);

    ResizeParams params(numColumns, &postEnvArray, &postEnvCols, nullptr, nullptr, nullptr, nullptr, &preEnvCols);
    resizeArrays(params);
}

void VisualDsp::checkFFTColumns(int numColumns) {
    ScopedLock sl(fftColumnLock);

    ResizeParams params(numColumns, nullptr, nullptr, &fftPreFXArray, &fftPreFXCols,
                        &phasePreFXArray, &phasePreFXCols, nullptr);

    resizeArrays(params);
}

void VisualDsp::checkEffectsColumns(int numColumns) {
    ScopedLock sl(fxColumnLock);

    ResizeParams params(numColumns, &postFXArray, &postFXCols, &fftPostFXArray,
                        &fftPostFXCols, &phasePostFXArray, &phasePostFXCols, &postEnvCols);
    resizeArrays(params);
}

/// Wave arrays
void VisualDsp::checkEnvWavColumns(int numColumns, int nextPow2, int overrideKey) {
    ScopedLock sl(envColumnLock);

    ResizeParams params(numColumns, &waveTimeArray, &waveTimeCols, nullptr, nullptr, nullptr, nullptr, nullptr);
    params.setExtraParams(nextPow2, -1, overrideKey, false);
    resizeArrays(params);
}

void VisualDsp::checkFFTWavColumns(int numColumns, int numHarms, int overrideKey) {
    ScopedLock sl(fftColumnLock);

    ResizeParams params(numColumns, nullptr, nullptr, &waveFFTArray, &waveFFTCols, &wavePhaseArray, &wavePhaseCols, nullptr);

    params.setExtraParams(-1, numHarms, overrideKey, false);
    resizeArrays(params);
}

void VisualDsp::checkEffectsWavColumns(int numColumns, int nextPow2, int numHarms, int overrideKey) {
    ScopedLock sl(fxColumnLock);

    ResizeParams params(numColumns, &postFXArray, &postFXCols, &fftPostFXArray,
                        &fftPostFXCols, &phasePostFXArray, &phasePostFXCols, &postEnvCols);

    params.setExtraParams(nextPow2, numHarms, overrideKey, false);
    resizeArrays(params);
}

void VisualDsp::resizeArrays(const ResizeParams& params) {
    bool adjustColumnSizes = ! params.isEnvelope && ! getSetting(DrawWave) && getSetting(CurrentMorphAxis) == Vertex::Red;
    int numHarmonics = 0;
    int nextPow2 = 0;
    int fftGridSize = 0;
    int fullGridSize = 0;
    int numColumns = params.numColumns;

    if (!adjustColumnSizes) {
        if (params.overridePow2 > 0) {
            nextPow2 = params.overridePow2;
        }

        if (params.overrideHarms > 0) {
            numHarmonics = params.overrideHarms;
        }

        if (params.overridePow2 < 0 && params.overrideHarms < 0) {
            getNumHarmonicsAndNextPower(numHarmonics, nextPow2);
            jassert(numHarmonics > 0 && nextPow2 > 0);
        }

        fftGridSize     = numColumns * numHarmonics;
        fullGridSize    = numColumns * nextPow2;
    }

    if (params.freqColumns) {
        params.freqColumns->resize(numColumns);
    }
    if (params.timeColumns) {
        params.timeColumns->resize(numColumns);
    }
    if (params.phaseColumns) {
        params.phaseColumns->resize(numColumns);
    }

    ScopedAlloc<int> mem(3 * numColumns);
    Buffer<int> timeSizes = mem.place(numColumns);
    Buffer<int> freqSizes = mem.place(numColumns);
    Buffer<int> keys      = mem.place(numColumns);

    int key = params.overrideKey >= 0 ? params.overrideKey : getObj(CycleMorphDocument).getCurrentMidiKey();

  #ifdef JUCE_DEBUG
    if (!params.isEnvelope && (params.freqColumns != nullptr || params.timeColumns != nullptr)) {
        // DBG("VisualDsp::resizeArrays"
        //     + String(" numColumns=") + String(numColumns)
        //     + " adjust=" + String(adjustColumnSizes ? 1 : 0)
        //     + " drawWave=" + String(getSetting(DrawWave))
        //     + " morphAxis=" + String(getSetting(CurrentMorphAxis))
        //     + " key=" + String(key)
        //     + " overridePow2=" + String(params.overridePow2)
        //     + " overrideHarms=" + String(params.overrideHarms)
        //     + " isEnvelope=" + String(params.isEnvelope ? 1 : 0));
    }
  #endif

    if (adjustColumnSizes) {
        fullGridSize = 0;
        fftGridSize = 0;

        for (int i = 0; i < numColumns; ++i) {
            key = i * (Constants::HighestMidiNote - Constants::LowestMidiNote) / numColumns + Constants::LowestMidiNote;
            getNumHarmonicsAndNextPower(numHarmonics, nextPow2, key);

            timeSizes[i]    = nextPow2;
            freqSizes[i]    = numHarmonics;
            keys[i]         = key;

            fullGridSize += nextPow2;
            fftGridSize += numHarmonics;
        }
    }

    // for e3 panel's benefit -- we still want the key values to span the range without adjusting column sizes
    else if (params.isEnvelope) {
        for (int i = 0; i < numColumns; ++i) {
            keys[i] = i * (Constants::HighestMidiNote - Constants::LowestMidiNote) / numColumns + Constants::LowestMidiNote;
        }
    } else {
        keys.set(key);
    }

    if (params.freqArray) {
        params.freqArray->resize(fftGridSize);
    }
    if (params.timeArray) {
        params.timeArray->resize(fullGridSize);
    }
    if (params.phaseArray) {
        params.phaseArray->resize(fftGridSize);
        params.phaseArray->withSize(fftGridSize).zero();
    }

    int timeOffset = 0;
    int freqOffset = 0;

    for (int i = 0; i < numColumns; ++i) {
        if (adjustColumnSizes) {
            nextPow2    = timeSizes[i];
            numHarmonics= freqSizes[i];
        }

        key = keys[i];
        float x = i / float(numColumns - 1);

        if (params.freqColumns) {
            (*params.freqColumns)[i] = Column(*params.freqArray + freqOffset, numHarmonics, x, key);
        }

        if (params.phaseColumns) {
            (*params.phaseColumns)[i] = Column(*params.phaseArray + freqOffset, numHarmonics, x, key);
        }

        if (params.timeColumns) {
            (*params.timeColumns)[i] = Column(*params.timeArray + timeOffset, nextPow2, x, key);
        }

        timeOffset += nextPow2;
        freqOffset += numHarmonics;
    }

    if (params.timeColumnsToCopy != nullptr && params.timeColumns != nullptr) {
        copyArrayOrParts((*params.timeColumnsToCopy), (*params.timeColumns));
    }
}

void VisualDsp::getNumHarmonicsAndNextPower(int& numHarmonics, int& nextPow2, int key) {
    int midiKey  = key >= 0 ? key : getObj(CycleMorphDocument).getCurrentMidiKey();
    numHarmonics = getObj(LogRegions).getRegion(midiKey).size();
    nextPow2     = NumberUtils::nextPower2(numHarmonics * 2);

  #ifdef JUCE_DEBUG
    static int logCount = 0;
    if (logCount < 24) {
        // DBG("VisualDsp::getNumHarmonicsAndNextPower"
        //     + String(" midiKey=") + String(midiKey)
        //     + " numHarmonics=" + String(numHarmonics)
        //     + " nextPow2=" + String(nextPow2));
        ++logCount;
    }
  #endif

    jassert(midiKey > 0);
    jassert(numHarmonics > 0);
    jassert(nextPow2 >= 2 * numHarmonics);
    jassert(nextPow2 <= 4096);
}

int VisualDsp::getTimeSamplingResolution() {
    int numHarmonics, nextPow2;
    getNumHarmonicsAndNextPower(numHarmonics, nextPow2);

    return nextPow2;
}

CriticalSection& VisualDsp::getColumnLock(int type) {
    switch (type) {
        case TimeColType:   return timeColumnLock;
        case EnvColType:    return envColumnLock;
        case FreqColType:   return fftColumnLock;
        case FXColType:     return fxColumnLock;

        default:
            return dummyLock;
    }
}
