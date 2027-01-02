#pragma once

#include "Processor.h"

namespace Effects {

class MixedInsert : public Processor {
public:
    explicit MixedInsert(std::initializer_list<Control> settings);

    int plotHeight() const override { return 0; }
    void prepareToPlay(double rate, int frames) final;
    void reset() final;
    void process(AudioBuffer<float>& audio) final;

private:
    virtual void prepareWet(double rate, int frames) = 0;
    virtual void resetWet() = 0;
    virtual void processWet(AudioBuffer<float>& audio) = 0;

    const std::atomic<float>& wet;
    dsp::DryWetMixer<float> mixer;
};

}
