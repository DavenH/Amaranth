#pragma once

#include <App/SingletonAccessor.h>
#include <Audio/CycleDsp/CycleDelay.h>

#include "AudioEffect.h"
#include "EffectParameterState.h"

class CycDelay :
        public Effect
    ,   private EffectParameterState::Sink {
public:
    enum DelayParam { Time, Feedback, SpinIters, Spin, Wet, numDelayParams };

    explicit CycDelay(SingletonRepo* repo);
    ~CycDelay() override;

    void processBuffer(AudioSampleBuffer& buffer) override;
    bool isEnabled() const override;
    void audioThreadUpdate() override;

    EffectParameterState& parameters() { return parameterState; }
    const EffectParameterState& parameters() const { return parameterState; }

    void setWetLevel(double value);
    bool setSpinAmount(double value);
    bool setFeedback(double value);
    bool setSpinIters(double value);
    bool setDelayTime(double value);
    static int calcSpinIters(double value);
    void recalculateWetBuffers(bool print = false);
    double calcDelayTime(double unitValue);

protected:
    bool doParamChange(int param, double value, bool doFurtherUpdate) override;

private:
    bool applyParameter(int param, double value, bool doFurtherUpdate) override;

    bool pendingWetBufferUpdate;
    int spinIters;
    int pendingSpinIters;
    double delayTime;
    double feedback;
    double spinAmount;
    double sampleRate;
    double wetLevel;

    CycleDsp::CycleDelay delays[2];
    EffectParameterState parameterState;
};
