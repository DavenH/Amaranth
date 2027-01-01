#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace Amaranth::VoiceModulation {

// Private instrument-bus protocol, version 1. Target numbers below 128 are
// MIDI CCs. The next 20 are stable utility slots, independent of patch titles.
constexpr int firstUtility = 128;
constexpr int slots = 20;
constexpr int count = firstUtility + slots;
// On an explicitly negotiated private bus only. Poly-pressure events are
// sample-timed by VST3 and fit in JUCE's inline MidiMessage storage.
constexpr int firstKey = 128 - slots;
constexpr auto transport = "amaranth.utility.v1";

inline bool validTarget(int target) {
    return (target > 0 && target < 120) || (target >= firstUtility && target < count);
}

inline juce::MidiMessage packet(int channel, int slot, int value) {
    return juce::MidiMessage::aftertouchChange(channel, firstKey + slot, value);
}

inline bool matches(const juce::MidiMessage& message) {
    return message.isAftertouch() && message.getNoteNumber() >= firstKey;
}

inline int slotOf(const juce::MidiMessage& message) {
    return message.getNoteNumber() - firstKey;
}

}
