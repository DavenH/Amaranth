#pragma once

#include <array>

#include <JuceHeader.h>

#include "Runtime/AudioProcessTypes.h"

namespace CycleV2 {

class MidiControlState {
public:
    static constexpr int channelCount = 16;

    struct UtilityRelease {
        std::array<float, Amaranth::VoiceModulation::slots> offsets {};
        size_t precedingEvents {};
    };

    void prepare(size_t maximumEventsPerChannel);
    void prepareVoice(AudioVoiceContext& voice) const;
    void setController(int controller, float value);
    void beginBlock();
    void offsetUtility(int channel, int slot, int value, size_t sampleOffset);
    void ingest(const MidiMessage& message, size_t sampleOffset);
    UtilityRelease releaseUtilities(int midiChannel) const;
    void populateVoice(AudioVoiceContext& voice, int midiChannel, const UtilityRelease* release = nullptr) const;
    void reset();
    size_t droppedEventCount() const { return droppedEvents; }

private:
    struct ChannelState {
        std::array<float, Amaranth::VoiceModulation::slots> offsets {};
        std::array<float, Amaranth::VoiceModulation::slots> initialOffsets {};
        float pressure {};
        float blockStartPressure {};
        std::array<float, 128> controllers {};
        std::array<float, 128> blockStartControllers {};
        std::vector<TimedControlEvent> events;
    };

    static int channelIndex(int midiChannel);

    std::array<ChannelState, channelCount> channels;
    size_t eventCapacity {};
    size_t droppedEvents {};
};

}
