#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace CycleV2 {

enum class MidiEventSource : uint8_t {
    PerformanceKeyboard,
    Hardware,
    PatternPlayback,
    EditorAudition
};

struct RealtimeMidiEvent {
    enum class Kind : uint8_t {
        NoteOn,
        NoteOff,
        Controller,
        ChannelPressure,
        AllNotesOff,
        AllSoundOff
    };

    Kind kind { Kind::NoteOn };
    MidiEventSource source { MidiEventSource::PerformanceKeyboard };
    uint8_t channel { 1 };
    uint8_t data1 {};
    uint8_t data2 {};
    double timestampSeconds {};
    uint64_t sequence {};
    uint32_t lifecycleSeed {};
    uint32_t sourceGeneration {};

    juce::MidiMessage toMidiMessage() const;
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

class RealtimeMidiEventQueue {
public:
    static constexpr size_t capacity = 2048;
    static constexpr size_t sourceCount = 4;

    RealtimeMidiEventQueue();

    bool enqueue(
            const juce::MidiMessage& message,
            MidiEventSource source,
            double timestampSeconds);
    bool dequeue(RealtimeMidiEvent& event);
    bool consumeRecoveryRequest(MidiEventSource source);
    void cancelSource(MidiEventSource source);
    bool isCurrent(const RealtimeMidiEvent& event) const;
    uint32_t generation(MidiEventSource source) const;
    size_t droppedEventCount() const { return droppedEvents.load(); }

private:
    struct Slot {
        std::atomic<size_t> sequence {};
        RealtimeMidiEvent event;
    };

    static bool convert(
            const juce::MidiMessage& message,
            MidiEventSource source,
            double timestampSeconds,
            uint64_t sequence,
            RealtimeMidiEvent& event);
    static size_t sourceIndex(MidiEventSource source);

    std::array<Slot, capacity> slots;
    std::array<std::atomic<bool>, sourceCount> recoveryRequested {};
    std::array<std::atomic<uint32_t>, sourceCount> sourceGenerations {};
    std::atomic<size_t> enqueuePosition {};
    std::atomic<size_t> dequeuePosition {};
    std::atomic<size_t> droppedEvents {};
    std::atomic<uint64_t> nextSequence {};
};

}
