#pragma once

#include <JuceHeader.h>

#include <optional>

namespace CycleV2 {

enum class OscillatorExecutionStrategy;
struct PreparedOscillatorProcessContext;
class PreparedCycleEnvelopeBank;

class OscillatorGuideRandom {
public:
    struct Offsets {
        uint32_t time;
        uint32_t magnitude;
        uint32_t phase;
    };

    void reset() { initialized = false; }
    std::optional<Offsets> prepare(
            const PreparedOscillatorProcessContext* context,
            OscillatorExecutionStrategy strategy,
            PreparedCycleEnvelopeBank& envelopes);
    juce::Random& noise() { return sourceNoise; }

private:
    juce::Random sourceNoise { 0 };
    int64_t noteSeed {};
    bool deterministic {};
    bool initialized {};
};

}
