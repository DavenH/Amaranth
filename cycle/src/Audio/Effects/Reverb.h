#pragma once

#include <Algo/Algo.h>
#include <Array/ScopedAlloc.h>
#include <Array/RingBuffer.h>
#include <Array/StereoBuffer.h>
#include <Thread/PendingAction.h>

#include "AudioEffect.h"
#include "EffectParameterState.h"

class SingletonRepo;

class ReverbEffect :
        public Effect
    ,   public MultiTimer
    ,   private EffectParameterState::Sink {
public:
    enum Action { blockSize, kernelSize, filterAction };
    enum Params { Size, Damp, Width, Highpass, Wet, numReverbParams };

    explicit ReverbEffect(SingletonRepo* repo);
    void processBuffer(AudioSampleBuffer& buffer) override;
    bool doParamChange(int index, double value, bool doFurtherUpdate) override;
    bool isEnabled() const override;
    void audioThreadUpdate() override;
    void timerCallback(int id) override;

    EffectParameterState& parameters() { return parameterState; }
    const EffectParameterState& parameters() const { return parameterState; }

    void setPendingAction(int action, int value);
    void createKernel(int size);
    void updateKernelSections();
    void updateParametersToTarget();
    void resetOutputBuffer();
    void setBlockSize(int size);
    void randomizePhase(Buffer<float> buffer);

private:
    bool applyParameter(int index, double value, bool doFurtherUpdate) override;
    void overrideRestoredParameter(int index, double& value, double productVersion) override;

    float roomSize;
    float wetLevel;
    float dryLevel;
    float width;
    float highpass;
    float perBlockDecay;
    float rolloffFactor;
    float feedbackFactor;

    Reverb model;
    StereoBuffer kernel;
    StereoBuffer outBuffer;

    PendingActionValue<int> blockSizeAction;
    PendingActionValue<int> kernelSizeAction;
    PendingAction kernelFilterAction;
    int64 timeSinceLastFilterAction;
    int64 timeSinceLastResizeAction;

    ConvReverb leftConv;
    ConvReverb rightConv;
    int delay1;
    int delay2;
    float phaseNoise;
    float magnNoise;
    unsigned int seed;
    ScopedAlloc<float> memory;
    ScopedAlloc<float> kernelMemory;
    ScopedAlloc<float> blockMemory;

    Buffer<float> hannWindow;
    Buffer<float> randBuff;
    Buffer<float> cumeBuff;
    Buffer<float> mergeBuffer;
    Buffer<float> phaseBuffer;
    Buffer<float> noiseArray;
    Buffer<float> overlapBuffer[2];
    ReadWriteBuffer phaseAccumBuffer[2];
    ReadWriteBuffer feedbackBuffer[2];

    Transform fft;
    EffectParameterState parameterState;
};
