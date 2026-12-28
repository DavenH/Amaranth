#pragma once

#include <Array/ScopedAlloc.h>
#include <Audio/CycleDsp/EqualizerCore.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Audio/SmoothedParameter.h>

#include "JuceHeader.h"
#include "AudioEffect.h"
#include "EffectParameterState.h"

class Equalizer :
        public Effect
    ,   private EffectParameterState::Sink {
public:
    static const int numPartitions = 5;
    static const int lowShelfPartition = 0;
    static const int highShelfPartition = numPartitions - 1;
    static const int numEqChannels = 3;
    static const int graphicEqChannel = numEqChannels - 1;
    static const int tapsPerBiquad = 6;

    enum Knobs {
        Band1Gain, Band2Gain, Band3Gain, Band4Gain, Band5Gain,
        Band1Freq, Band2Freq, Band3Freq, Band4Freq, Band5Freq, numParams
    };

    explicit Equalizer(SingletonRepo* repo);
    ~Equalizer() override;
    void init() override;

    void clearGraphicBuffer();
    void processBuffer(AudioSampleBuffer& buffer) override;
    void processVertexBuffer(Buffer<Float32> inputBuffer);
    void updatePartition(int index);
    bool doParamChange(int index, double value, bool doFurtherUpdate) override;
    void updateSmoothedParameters(int deltaSamples);
    void setSampleRate(double sampleRate);
    void updateParametersToTarget();

    bool isEnabled() const override;
    double getFrequencyTarget(int index) const { return partitions[index].centreFreq.getTargetValue(); }
    double getGainTarget(int index) const { return partitions[index].gainDB.getTargetValue(); }
    double getFrequency(int index) const { return partitions[index].centreFreq.getCurrentValue(); }
    double getGain(int index) const { return partitions[index].gainDB.getCurrentValue(); }
    EffectParameterState& parameters() { return parameterState; }
    const EffectParameterState& parameters() const { return parameterState; }

    static double calcGain(double value) { return CycleDsp::equalizerGainDecibels(static_cast<float>(value)); }
    static double calcGainKnobValue(double gainDb) { return CycleDsp::equalizerGainUnitValue(static_cast<float>(gainDb)); }
    static double calcFreq(double value, double logTension);
    static double calcKnobValue(double value, double logTension);

private:
    struct EqPartition {
        EqPartition() :
                gainDB      (0.0)
            ,   centreFreq  (100.0) {
        }

        SmoothedParameter gainDB;
        SmoothedParameter centreFreq;
    };

    bool applyParameter(int index, double value, bool doFurtherUpdate) override;
    void finishedRestoringEffect() override;
    void updateFilters();

    CriticalSection stateLock;
    double samplerate;
    int filterOrder;
    bool isButterworth;
    EqPartition partitions[numPartitions];
    CycleDsp::EqualizerCore core;
    ScopedAlloc<Float32> overflowBuffer;
    EffectParameterState parameterState;
};
