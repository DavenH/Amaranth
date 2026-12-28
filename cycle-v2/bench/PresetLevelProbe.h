#pragma once

#include <JuceHeader.h>

namespace PresetLevelProbe {

constexpr int rate = 48000;
constexpr int block = 256;
constexpr int warmup = 16;
constexpr int hold = 480;
constexpr int blocks = 768;
constexpr int seed = 4721;
constexpr int legacyOffset = 12;
constexpr float attenuation = 1.f / 16384.f;

inline juce::MidiBuffer events(const juce::String& pitches, int offset) {
    const auto notes = juce::StringArray::fromTokens(pitches, ",", "");
    juce::MidiBuffer midi;
    if (notes.isEmpty() || notes.size() > 8) {
        return {};
    }
    for (const auto& token : notes) {
        const int note = token.getIntValue();
        if (juce::String(note) != token || note < 0 || note + legacyOffset > 127) {
            return {};
        }
        midi.addEvent(juce::MidiMessage::noteOn(1, note + offset, 0.8f), warmup * block);
        midi.addEvent(juce::MidiMessage::noteOff(1, note + offset), (warmup + hold) * block);
    }
    return midi;
}

}
