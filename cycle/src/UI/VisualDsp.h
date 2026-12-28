#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <vector>

#include <Algo/FFT.h>
#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>
#include <Array/Column.h>
#include <Array/ScopedAlloc.h>
#include <Obj/Ref.h>

#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../Curve/ScratchContext.h"
#include "../Updating/GraphicPreparationObservation.h"

class EnvRasterizer;
class OscillatorLayerState;
class PathRepo;
class Unison;

class ResizeParams {
public:
    ResizeParams(
            int numColumns,
            ScopedAlloc<Float32>* timeArray, std::vector<Column>* timeColumns,
            ScopedAlloc<Float32>* freqArray, std::vector<Column>* freqColumns,
            ScopedAlloc<Float32>* phaseArray, std::vector<Column>* phaseColumns,
            std::vector<Column>* timeColumnsToCopyFrom) :
            numColumns        (numColumns)
        ,   timeArray         (timeArray)
        ,   freqArray         (freqArray)
        ,   phaseArray        (phaseArray)
        ,   timeColumns       (timeColumns)
        ,   freqColumns       (freqColumns)
        ,   phaseColumns      (phaseColumns)
        ,   timeColumnsToCopy (timeColumnsToCopyFrom) {
    }

    void setExtraParams(int overrideLength, int overrideHarms, int overrideKey, bool isEnvelope) {
        this->overridePow2 = overrideLength;
        this->overrideHarms = overrideHarms;
        this->overrideKey = overrideKey;
        this->isEnvelope = isEnvelope;
    }

    bool isEnvelope {};
    int numColumns;
    int overridePow2 { -1 };
    int overrideHarms { -1 };
    int overrideKey { -1 };

    ScopedAlloc<Float32>* timeArray;
    ScopedAlloc<Float32>* freqArray;
    ScopedAlloc<Float32>* phaseArray;
    std::vector<Column>* timeColumns;
    std::vector<Column>* freqColumns;
    std::vector<Column>* phaseColumns;
    std::vector<Column>* timeColumnsToCopy;
};

// One control-thread numeric owner. Hosts retain preparation ordering, locking and
// publication; this service never schedules updates, owns a timer or calls a panel.
class VisualDsp : public SingletonAccessor {
    friend class PhaseTrackingTest;
    friend class VisualDspColumnCopyTest;
    friend class OscillatorLayerProofAccess;

public:
    enum StageType { TimeStage, EnvStage, FFTStage, FXStage };
    enum ColType { TimeColType, EnvColType, FreqColType, FXColType };

    struct Preparation {
        // C1's Waveform3D drawable unit width, not the spectrum viewport's width.
        int surfaceWidthPixels;
        std::array<bool, FXStage + 1> reduced {};
    };

    static constexpr int defaultScratchPanelResolution = 256;

    // The optional path sink receives C1's original scratch publication in place.
    // Numeric preparation does not require it; all borrowed services outlive this owner.
    explicit VisualDsp(SingletonRepo* repo, PathRepo* paths = nullptr,
                       int scratchPanelResolution = defaultScratchPanelResolution);

    void init() override;
    void reset() override;
    void destroyArrays();

    // Prepare exactly one existing stage. No upstream preparation is implicit.
    // The host serializes calls and retains the calculation lock through any
    // dependent capture/publication (as C1 does through its repaint requests).
    void prepareStage(StageType stage, const Preparation& preparation,
                      const GraphicPreparationObservation::Handle& observation = {});
    void calcWaveSpectrogram(int numColumns, const Preparation& preparation);

    float getScratchPosition(int scratchChannel);
    float getScratchPosition(int scratchChannel, float unitPosition);
    int getTimeSamplingResolution();
    void getNumHarmonicsAndNextPower(int& numHarmonics, int& nextPow2, int key = -1);
    int getPhaseScaleFactor() const { return phaseScaleFactor; }
    int getEnvelopeResolution() const { return volumeEnv.size(); }

    // Borrowed numeric storage under the existing calculation/column-lock lifetime.
    // Frontends must make owning, pointer-free products before crossing threads.
    const std::vector<Column>& getFreqColumns();
    const std::vector<Column>& getTimeColumns();
    // Exact C1 selection recipe; negative means no column. O(1), no preparation.
    static int columnIndex(float position, std::size_t count);
    Buffer<float> getFreqColumn(float position, bool isMags);
    Buffer<float> getTimeArray();
    Buffer<float> getFreqArray();
    Buffer<float> getPanelSpeedEnv() { return scratchEnvPanel; }

    void rasterizeAllEnvs(int numColumns);
    void rasterizeEnv(int envEnum, int numColumns);
    void rasterizeEnv(Buffer<Float32> env, Buffer<Float32> zoomArray,
                      int type, EnvRasterizer& rasterizer,
                      bool doRestore = true,
                      MeshLibrary::EnvProps* propsOverride = nullptr);
    void resizeArrays(const ResizeParams& params);

    CriticalSection& getCalculationLock();
    CriticalSection& getEnvelopeLock() { return graphicEnvLock; }
    CriticalSection& getColumnLock(int type);
    const ScratchContext& getScratchContext(int scratchChannel);

private:
    void calcTimeDomain(int numColumns, const Preparation& preparation);
    void calcSpectrogram(int numColumns, const Preparation& preparation);
    void processThroughEffects(int numColumns, const Preparation& preparation);
    void processThroughEnvelopes(int numColumns, const Preparation& preparation);
    void processFrequency(std::vector<Column>& columns, bool processUnison);
    void unwrapPhaseColumns(std::vector<Column>& phaseColumns, const Preparation& preparation);
    void trackWavePhaseEnvelope();

    void checkFFTColumns(int numColumns);
    void checkEffectsColumns(int numColumns);
    void checkTimeColumns(int numColumns);
    void checkEnvelopeColumns(int numColumns);
    void checkFFTWavColumns(int numColumns, int numHarms, int overrideKey);
    void checkEffectsWavColumns(int numColumns, int nextPow2, int numHarms, int overrideKey);
    void checkEnvWavColumns(int numColumns, int nextPow2, int overrideKey);

    bool areAnyFXActive();
    bool getScratchTimeForLayer(MeshLibrary::Properties* props, int sampleIndex, float fallback, float& scratchTime);
    void updateScratchContexts(int numColumns);
    static void copyArrayOrParts(const std::vector<Column>& srcColumns, std::vector<Column>& destColumns);
    static bool logColumnNaNOnce(const char* label, const Column& column, int col);
    static bool logColumnsNaNOnce(const char* label, const std::vector<Column>& columns);

    const int scratchPanelResolution;
    int phaseScaleFactor {};
    ScratchContext defaultScratchContext;
    std::map<int, int> sizeToIndex;

    static constexpr int numFFTOrders = 11;
    Transform ffts[numFFTOrders];

    ScopedAlloc<Float32> zoomProgress;
    ScopedAlloc<Float32> fftPreFXArray;
    ScopedAlloc<Float32> fftPostFXArray;
    ScopedAlloc<Float32> preEnvArray;
    ScopedAlloc<Float32> postEnvArray;
    ScopedAlloc<Float32> postFXArray;
    ScopedAlloc<Float32> phasePreFXArray;
    ScopedAlloc<Float32> phasePostFXArray;
    ScopedAlloc<Float32> waveTimeArray;
    ScopedAlloc<Float32> waveFFTArray;
    ScopedAlloc<Float32> wavePhaseArray;
    ScopedAlloc<Float32> volumeEnv;
    ScopedAlloc<Float32> scratchEnv;
    ScopedAlloc<Float32> pitchEnv;
    ScopedAlloc<Float32> scratchEnvPanel;

    CriticalSection timeColumnLock;
    CriticalSection envColumnLock;
    CriticalSection fftColumnLock;
    CriticalSection fxColumnLock;
    CriticalSection graphicEnvLock;
    CriticalSection dummyLock;
    CriticalSection calculationLock;

    std::vector<ScratchContext> scratchContexts;
    std::vector<Column> preEnvCols;
    std::vector<Column> postEnvCols;
    std::vector<Column> postFXCols;
    std::vector<Column> fftPreFXCols;
    std::vector<Column> fftPostFXCols;
    std::vector<Column> phasePreFXCols;
    std::vector<Column> phasePostFXCols;
    std::vector<Column> waveTimeCols;
    std::vector<Column> waveFFTCols;
    std::vector<Column> wavePhaseCols;

    Ref<Unison> unison;
    Ref<MeshLibrary> meshLib;
    Ref<OscillatorLayerState> oscillatorLayers;
    Ref<TimeRasterizer> timeRasterizer;
    Ref<SpectRasterizer> spectRasterizer;
    Ref<PhaseRasterizer> phaseRasterizer;
    PathRepo* paths;
};
