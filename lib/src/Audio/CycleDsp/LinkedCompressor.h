#pragma once

#include <JuceHeader.h>

namespace CycleDsp {

class LinkedCompressor {
public:
    void prepare(double sampleRate, int maximumFrames);
    void configure(float threshold, float ratio, float attack, float release, float makeupDb);
    void reset() { detector.reset(); }
    float process(float* left, float* right, int frames);

private:
    float makeup { 1.f };
    juce::dsp::Compressor<float> detector;
    juce::AudioBuffer<float> peaks;
};

}
