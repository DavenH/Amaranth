#pragma once

#include "Playback/OutputClock.h"
#include "Project/AudioAsset.h"

namespace Daw {

// One independent cue at the device output. The producer retains and
// releases buffers, even after the callback has reached the end.
class SampleAudition {
public:
    void start(std::shared_ptr<const AudioAsset::Samples> audio, double sampleRate, juce::Range<int> range,
            float clipDb = 0.f);
    void stop();
    void mix(juce::AudioBuffer<float>& output, double sampleRate, double presentationTime);
    double audibleSeconds(double time) const;
    void setGain(float db) { gain = juce::Decibels::decibelsToGain(db); }
    void setClipGain(float db) { clipGain = juce::Decibels::decibelsToGain(db); }
    int position() const { return cursor.load(); }

private:
    OutputClock clock;
    std::atomic<double> audibleEnd { 0. };
    juce::SpinLock lock;
    std::shared_ptr<const AudioAsset::Samples> samples;
    double rate = 0.;
    int end = 0;
    std::atomic<int> cursor { -1 };
    std::atomic<float> clipGain { 1.f };
    std::atomic<float> gain { juce::Decibels::decibelsToGain(-12.f) };
};

}
