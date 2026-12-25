#pragma once

#include <JuceHeader.h>

namespace Amaranth {

enum class MidiEventSource : uint8_t {
    PerformanceKeyboard,
    Hardware,
    PatternPlayback,
    EditorAudition
};

class MidiEventSink {
public:
    virtual ~MidiEventSink() = default;

    // Pattern transport calls this on the message thread before scheduling notes.
    virtual void setPlaybackTempo(double) {}
    virtual bool enqueueMidiMessage(
            const juce::MidiMessage& message,
            MidiEventSource source) = 0;
    virtual bool enqueueMidiMessageAt(
            const juce::MidiMessage& message,
            MidiEventSource source,
            double timestampSeconds) {
        (void) timestampSeconds;
        return enqueueMidiMessage(message, source);
    }
    virtual void releaseMidiSource(MidiEventSource source) = 0;
};

inline constexpr size_t midiQueueCapacity = 2048;
}
