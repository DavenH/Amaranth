#pragma once

#include <JuceHeader.h>

namespace Daw {

// The audio position advances in blocks. Between transport changes, follow
// display time and correct the phase gradually against the audio clock.
class Playhead {
public:
    double advance(double seconds, double position, juce::uint64 pass, double bpm, double blockSeconds) {
        const double elapsed = seconds - lastFrame;
        // Use alternate frames on a 120 Hz display, keeping 60 Hz displays at native cadence.
        if (pass == lastPass && elapsed > 0. && elapsed < 1. / 96.) {
            return beat;
        }
        const double rate = bpm / 60.;
        const double predicted = beat + elapsed * rate;
        const double error = position - predicted;
        if (pass != lastPass || elapsed <= 0. || elapsed > 0.1 || std::abs(error) > rate * 0.1) {
            beat = position;
        } else {
            // Centre the audio block's timing uncertainty and never run ahead of it.
            const double correction = (error - 0.5 * blockSeconds * rate) * elapsed * 6.;
            beat = juce::jmin(position, juce::jmax(beat, predicted + correction));
        }
        lastFrame = seconds;
        lastPass = pass;
        return beat;
    }

private:
    juce::uint64 lastPass = 0;
    double lastFrame = 0.;
    double beat = 0.;
};

}
