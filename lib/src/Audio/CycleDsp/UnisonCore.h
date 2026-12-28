#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace CycleDsp {

constexpr int maximumUnisonOrder = 10; // Group knob and jitter table
constexpr int maximumUnisonVoices = 36; // Largest individual factory layout
constexpr float maximumUnisonDetuneCents = 70.f;

struct UnisonGroupConfiguration {
    int order { 1 };
    float detuneWidthCents { maximumUnisonDetuneCents * 0.5f };
    float panSpread { 1.f };
    float phaseSpread { 0.5f };
    float jitter { 0.5f };
    bool enabled { true };
};

struct UnisonIndividualConfiguration {
    int order { 1 };
    float detuneWidthCents { maximumUnisonDetuneCents * 0.5f };
    std::array<float, maximumUnisonVoices> detunePositions;
    std::array<float, maximumUnisonVoices> pans;
    std::array<float, maximumUnisonVoices> phaseCycles {};
    bool enabled { true };

    UnisonIndividualConfiguration() {
        detunePositions.fill(0.5f);
        pans.fill(0.5f);
    }
};

struct UnisonVoice {
    float detunePosition { 0.5f };
    float detuneCents {};
    float pan { 0.5f };
    float phaseCycles {};
};

struct UnisonVoiceLayout {
    int order { 1 };
    std::array<UnisonVoice, maximumUnisonVoices> voices {};

    const UnisonVoice& operator[](int index) const { return voices[(size_t) index]; }
};

struct UnisonPhaseTrajectory {
    float initialPhaseCycles {};
    double driftCyclesPerSecond {};

    double phaseAt(double seconds) const;
};

struct UnisonPhaseSegment {
    double startSeconds {};
    double startPhaseCycles {};
    double endSeconds {};
    double endPhaseCycles {};
};

class UnisonCore {
public:
    static int orderFromUnitValue(double unitValue);
    static float detuneCentsFromPosition(float position, float widthCents);
    static float voiceLevelScale(int order);

    static UnisonVoiceLayout makeGroupLayout(const UnisonGroupConfiguration& configuration);
    static UnisonVoiceLayout makeIndividualLayout(
            const UnisonIndividualConfiguration& configuration);
    static UnisonPhaseTrajectory phaseTrajectory(
            int midiNote,
            float detuneCents,
            float initialPhaseCycles);
    static std::vector<UnisonPhaseSegment> phaseSegments(
            const UnisonPhaseTrajectory& trajectory,
            double durationSeconds);
    static std::vector<UnisonPhaseSegment> phaseSegmentsForPitchEnvelope(
            int midiNote,
            float detuneCents,
            float initialPhaseCycles,
            double durationSeconds,
            const std::vector<float>& unitPitchValues);

    static double frequencyForMidiNote(int midiNote, float detuneCents = 0.f);
    static double frequencyForMidiPitch(double midiPitch, float detuneCents = 0.f);
    static double pitchSemitonesForUnitValue(double unitPitch);
    static double wrapSignedPhase(double cycles);
};

}
