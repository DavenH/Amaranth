#pragma once

#include "CompressorCurve.h"

namespace CycleDsp {

class LinkedCompressor {
public:
    void prepare(double sampleRate, int maximumFrames);
    void configure(float threshold, float ratio, float attack, float release, float makeupDb,
            float width = 0, Amaranth::ControlBend bend = {});
    void reset() { detector.reset(); }
    float process(float* left, float* right, int frames);

private:
    float attackMs = -1;
    float releaseMs = -1;
    float makeupDecibels {};
    float makeup { 1.f };
    juce::dsp::BallisticsFilter<float> detector;
    CompressorCurve curve;
    juce::AudioBuffer<float> peaks;
};

}
