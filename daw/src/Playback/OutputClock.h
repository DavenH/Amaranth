#pragma once

#include <JuceHeader.h>

namespace Daw {

class OutputPlayer final : public juce::AudioSourcePlayer {
public:
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int,
            const juce::AudioIODeviceCallbackContext&) override;
    double presentationTime() const { return presentation; }

private:
    double latency = 0.;
    double presentation = 0.;
    double anchor = 0.;
};

class OutputClock {
public:
    struct Position {
        double beat = 0.;
        juce::uint64 pass = 0;
        juce::uint64 firstPass = 0;
    };

    void reset(juce::uint64 pass = 0);
    void publish(double time, double beat, double duration, double bpm, juce::uint64 pass = 0);
    Position positionAt(double time, double fallback) const;
    double at(double time, double fallback) const { return positionAt(time, fallback).beat; }

private:
    struct Segment {
        double time, beat, duration, beatsPerSecond;
        juce::uint64 pass;
    };

    mutable juce::SpinLock lock;
    std::vector<Segment> history = std::vector<Segment>(8192);
    size_t count = 0;
    juce::uint64 firstPass = 0;
};

}
