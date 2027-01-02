#pragma once

#include <Array/Buffer.h>

#include <cstddef>
#include <vector>

namespace CycleDsp {

double delayTimeSeconds(double unitValue, double bpm, int beatsPerMeasure);
int delaySpinIterations(double unitValue);
double delaySpinUnitValueForIterations(int iterations);

enum class DelayChannel {
    Left,
    Right
};

float delayPan(DelayChannel channel, int index, int iterations, float spin);

struct DelayConfiguration {
    double sampleRate { 44100.0 };
    double delaySeconds { 0.5 };
    float feedback { 0.5f };
    float spin { 1.f };
    float wet { 0.9f };
    int spinIterations { 1 };
    DelayChannel channel { DelayChannel::Left };
};

class CycleDelay {
public:
    void configure(const DelayConfiguration& configuration);
    // Vary controls within the history reserved by configure(), retaining existing echoes.
    void updateTaps(double seconds, float feedback, float spin, float wet);
    void reset();
    void process(Buffer<float> buffer);

private:
    struct SpinState {
        float pan {};
        float startingLevel {};
        size_t inputDelaySamples {};
        size_t spinDelaySamples {};
        std::vector<float> buffer;
    };

    void prepareTaps();
    static bool hasSameLayout(
            const DelayConfiguration& first,
            const DelayConfiguration& second);

    DelayConfiguration configuration;
    std::vector<float> inputBuffer;
    std::vector<SpinState> spinStates;
    size_t readPosition {};
    float feedbackPower {};
    bool configured {};
};

}
