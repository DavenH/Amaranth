#include "Runtime/RealtimeMidiEventQueue.h"
#include "Midi/VoiceModulation.h"

namespace CycleV2 {

using namespace juce;

namespace {

uint32_t mixLifecycleSeed(double timestampSeconds, uint64_t sequence) {
    const uint64_t timestampMicros = timestampSeconds > 0.0
            ? (uint64_t) (timestampSeconds * 1000000.0)
            : 0u;
    uint64_t value = timestampMicros ^ (sequence + 0x9e3779b97f4a7c15ull);
    value = (value ^ (value >> 30u)) * 0xbf58476d1ce4e5b9ull;
    value = (value ^ (value >> 27u)) * 0x94d049bb133111ebull;
    value ^= value >> 31u;
    return (uint32_t) value ^ (uint32_t) (value >> 32u);
}

}

RealtimeMidiEventQueue::RealtimeMidiEventQueue() {
    static_assert((capacity & (capacity - 1)) == 0, "MIDI queue capacity must be a power of two");
    for (size_t index = 0; index < slots.size(); ++index) {
        slots[index].sequence.store(index, std::memory_order_relaxed);
    }
}

MidiMessage RealtimeMidiEvent::toMidiMessage() const {
    switch (kind) {
        case Kind::NoteOn:
            return MidiMessage::noteOn((int) channel, (int) data1, data2);

        case Kind::NoteOff:
            return MidiMessage::noteOff((int) channel, (int) data1, data2);

        case Kind::Controller:
            return MidiMessage::controllerEvent((int) channel, (int) data1, (int) data2);

        case Kind::PitchWheel:
            return MidiMessage::pitchWheel(channel, data1 | (data2 << 7));

        case Kind::ChannelPressure:
            return MidiMessage::channelPressureChange((int) channel, (int) data1);

        case Kind::Utility:
            return Amaranth::VoiceModulation::packet(channel, data1, data2);

        case Kind::AllNotesOff:
            return MidiMessage::allNotesOff((int) channel);

        case Kind::AllSoundOff:
            return MidiMessage::allSoundOff((int) channel);
    }

    return {};
}

bool RealtimeMidiEventQueue::enqueue(
        const MidiMessage& message,
        MidiEventSource source,
        double timestampSeconds,
        bool utilityBus) {
    RealtimeMidiEvent converted;
    const uint64_t sequence = nextSequence.fetch_add(1, std::memory_order_relaxed);
    if (!convert(message, source, timestampSeconds, utilityBus, sequence, converted)) {
        return false;
    }
    converted.sourceGeneration = sourceGenerations[sourceIndex(source)].load(
            std::memory_order_acquire);

    size_t position = enqueuePosition.load(std::memory_order_relaxed);
    for (;;) {
        Slot& slot = slots[position & (capacity - 1)];
        const size_t slotSequence = slot.sequence.load(std::memory_order_acquire);
        const intptr_t difference = (intptr_t) slotSequence - (intptr_t) position;
        if (difference == 0) {
            if (enqueuePosition.compare_exchange_weak(
                    position,
                    position + 1,
                    std::memory_order_relaxed)) {
                slot.event = converted;
                slot.sequence.store(position + 1, std::memory_order_release);
                return true;
            }
        } else if (difference < 0) {
            droppedEvents.fetch_add(1, std::memory_order_relaxed);
            recoveryRequested[sourceIndex(source)].store(true, std::memory_order_release);
            return false;
        } else {
            position = enqueuePosition.load(std::memory_order_relaxed);
        }
    }
}

bool RealtimeMidiEventQueue::dequeue(RealtimeMidiEvent& event) {
    size_t position = dequeuePosition.load(std::memory_order_relaxed);
    Slot& slot = slots[position & (capacity - 1)];
    const size_t slotSequence = slot.sequence.load(std::memory_order_acquire);
    const intptr_t difference = (intptr_t) slotSequence - (intptr_t) (position + 1);
    if (difference != 0) {
        return false;
    }

    dequeuePosition.store(position + 1, std::memory_order_relaxed);
    event = slot.event;
    slot.sequence.store(position + capacity, std::memory_order_release);
    return true;
}

bool RealtimeMidiEventQueue::consumeRecoveryRequest(MidiEventSource source) {
    return recoveryRequested[sourceIndex(source)].exchange(false, std::memory_order_acq_rel);
}

void RealtimeMidiEventQueue::cancelSource(MidiEventSource source) {
    sourceGenerations[sourceIndex(source)].fetch_add(1, std::memory_order_acq_rel);
}

bool RealtimeMidiEventQueue::isCurrent(const RealtimeMidiEvent& event) const {
    return event.sourceGeneration == generation(event.source);
}

uint32_t RealtimeMidiEventQueue::generation(MidiEventSource source) const {
    return sourceGenerations[sourceIndex(source)].load(std::memory_order_acquire);
}

bool RealtimeMidiEventQueue::convert(
        const MidiMessage& message,
        MidiEventSource source,
        double timestampSeconds,
        bool utilityBus,
        uint64_t sequence,
        RealtimeMidiEvent& event) {
    event.source = source;
    event.channel = (uint8_t) jlimit(1, 16, message.getChannel());
    event.timestampSeconds = timestampSeconds;
    event.sequence = sequence;
    event.lifecycleSeed = mixLifecycleSeed(timestampSeconds, sequence);

    if (utilityBus && Amaranth::VoiceModulation::matches(message)) {
        event.kind = RealtimeMidiEvent::Kind::Utility;
        event.data1 = (uint8_t) Amaranth::VoiceModulation::slotOf(message);
        event.data2 = (uint8_t) message.getAfterTouchValue();
        return true;
    }
    if (message.isNoteOn()) {
        event.kind = RealtimeMidiEvent::Kind::NoteOn;
        event.data1 = (uint8_t) message.getNoteNumber();
        event.data2 = (uint8_t) roundToInt(message.getFloatVelocity() * 127.f);
        return true;
    }
    if (message.isNoteOff()) {
        event.kind = RealtimeMidiEvent::Kind::NoteOff;
        event.data1 = (uint8_t) message.getNoteNumber();
        event.data2 = (uint8_t) roundToInt(message.getFloatVelocity() * 127.f);
        return true;
    }
    if (message.isAllSoundOff()) {
        event.kind = RealtimeMidiEvent::Kind::AllSoundOff;
        return true;
    }
    if (message.isAllNotesOff()) {
        event.kind = RealtimeMidiEvent::Kind::AllNotesOff;
        return true;
    }
    if (message.isController()) {
        event.kind = RealtimeMidiEvent::Kind::Controller;
        event.data1 = (uint8_t) message.getControllerNumber();
        event.data2 = (uint8_t) message.getControllerValue();
        return true;
    }
    if (message.isPitchWheel()) {
        event.kind = RealtimeMidiEvent::Kind::PitchWheel;
        event.data1 = message.getRawData()[1];
        event.data2 = message.getRawData()[2];
        return true;
    }
    if (message.isChannelPressure()) {
        event.kind = RealtimeMidiEvent::Kind::ChannelPressure;
        event.data1 = (uint8_t) message.getChannelPressureValue();
        return true;
    }

    return false;
}

size_t RealtimeMidiEventQueue::sourceIndex(MidiEventSource source) {
    switch (source) {
        case MidiEventSource::PerformanceKeyboard: return 0u;
        case MidiEventSource::Hardware: return 1u;
        case MidiEventSource::PatternPlayback: return 2u;
        case MidiEventSource::EditorAudition: return 3u;
    }
    return 0u;
}

}
