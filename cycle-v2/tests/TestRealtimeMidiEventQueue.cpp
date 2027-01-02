#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Runtime/RealtimeMidiEventQueue.h"
#include "Midi/VoiceModulation.h"

using namespace CycleV2;
using namespace juce;

TEST_CASE("Utility offsets require a negotiated instrument bus", "[cycle-v2][midi][realtime][expression]") {
    RealtimeMidiEventQueue queue;
    const auto packet = Amaranth::VoiceModulation::packet(16, 19, 93);
    REQUIRE_FALSE(queue.enqueue(packet, MidiEventSource::Hardware, 1.));
    REQUIRE_FALSE(queue.enqueue(MidiMessage::aftertouchChange(16, 60, 93), MidiEventSource::Hardware, 1., true));
    REQUIRE(queue.enqueue(packet, MidiEventSource::Hardware, 1., true));
    RealtimeMidiEvent event;
    REQUIRE(queue.dequeue(event));
    REQUIRE(event.kind == RealtimeMidiEvent::Kind::Utility);
    REQUIRE(event.channel == 16);
    REQUIRE(event.data1 == 19);
    REQUIRE(event.data2 == 93);
    REQUIRE(event.toMidiMessage().getAfterTouchValue() == 93);
    REQUIRE_FALSE(queue.dequeue(event));
}

TEST_CASE("Realtime MIDI queue preserves supported event data and source",
        "[cycle-v2][midi][realtime]") {
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(2, 64, (uint8) 101),
            MidiEventSource::PerformanceKeyboard,
            12.5));
    REQUIRE(queue.enqueue(
            MidiMessage::controllerEvent(2, 1, 93),
            MidiEventSource::Hardware,
            12.6));

    RealtimeMidiEvent event;
    REQUIRE(queue.dequeue(event));
    REQUIRE(event.kind == RealtimeMidiEvent::Kind::NoteOn);
    REQUIRE(event.source == MidiEventSource::PerformanceKeyboard);
    REQUIRE(event.channel == 2);
    REQUIRE(event.data1 == 64);
    REQUIRE(event.data2 == 101);
    REQUIRE(event.timestampSeconds == 12.5);
    const uint32_t noteLifecycleSeed = event.lifecycleSeed;

    REQUIRE(queue.dequeue(event));
    REQUIRE(event.kind == RealtimeMidiEvent::Kind::Controller);
    REQUIRE(event.source == MidiEventSource::Hardware);
    REQUIRE(event.data1 == 1);
    REQUIRE(event.data2 == 93);
    REQUIRE(event.lifecycleSeed != noteLifecycleSeed);
    REQUIRE_FALSE(queue.dequeue(event));
}

TEST_CASE("Realtime MIDI retriggers receive distinct clock-scoped lifecycle seeds",
        "[cycle-v2][midi][realtime][guide]") {
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::Hardware,
            42.25));
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::Hardware,
            42.25));

    RealtimeMidiEvent first;
    RealtimeMidiEvent retrigger;
    REQUIRE(queue.dequeue(first));
    REQUIRE(queue.dequeue(retrigger));
    REQUIRE(first.lifecycleSeed != retrigger.lifecycleSeed);

    RealtimeMidiEventQueue laterQueue;
    REQUIRE(laterQueue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::Hardware,
            42.5));
    RealtimeMidiEvent later;
    REQUIRE(laterQueue.dequeue(later));
    REQUIRE(later.lifecycleSeed != first.lifecycleSeed);
}

TEST_CASE("Realtime MIDI queue overflow requests source-scoped recovery",
        "[cycle-v2][midi][realtime]") {
    const auto source = GENERATE(MidiEventSource::PerformanceKeyboard,
            MidiEventSource::Hardware, MidiEventSource::PatternPlayback, MidiEventSource::EditorAudition);
    RealtimeMidiEventQueue queue;
    for (size_t index = 0; index < RealtimeMidiEventQueue::capacity; ++index) {
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 60, (uint8) 100),
                source,
                (double) index));
    }

    REQUIRE_FALSE(queue.enqueue(
            MidiMessage::noteOff(1, 60),
            source,
            1000.0));
    REQUIRE(queue.droppedEventCount() == 1);
    REQUIRE(queue.consumeRecoveryRequest(source));
    REQUIRE_FALSE(queue.consumeRecoveryRequest(source));
}

TEST_CASE("Canceling pattern playback invalidates queued notes without touching the keyboard",
        "[cycle-v2][midi][realtime][sequence]") {
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PatternPlayback, 42.137));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 64, (uint8) 100),
            MidiEventSource::PerformanceKeyboard, 42.0));

    RealtimeMidiEvent pattern;
    RealtimeMidiEvent keyboard;
    REQUIRE(queue.dequeue(pattern));
    REQUIRE(queue.dequeue(keyboard));
    REQUIRE(queue.isCurrent(pattern));
    REQUIRE(queue.isCurrent(keyboard));

    queue.cancelSource(MidiEventSource::PatternPlayback);
    REQUIRE_FALSE(queue.isCurrent(pattern));
    REQUIRE(queue.isCurrent(keyboard));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 67, (uint8) 100),
            MidiEventSource::PatternPlayback, 42.319));
    REQUIRE(queue.dequeue(pattern));
    REQUIRE(queue.isCurrent(pattern));
    REQUIRE(pattern.timestampSeconds == 42.319);
}

TEST_CASE("All Sound Off retains its hard-stop event type in the realtime queue",
        "[cycle-v2][midi][realtime][sequence][stop]") {
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(MidiMessage::allSoundOff(1),
            MidiEventSource::PatternPlayback, 4.0));
    REQUIRE(queue.enqueue(MidiMessage::allNotesOff(1),
            MidiEventSource::PerformanceKeyboard, 4.0));
    RealtimeMidiEvent event;
    REQUIRE(queue.dequeue(event));
    REQUIRE(event.kind == RealtimeMidiEvent::Kind::AllSoundOff);
    REQUIRE(event.toMidiMessage().isAllSoundOff());
    REQUIRE(queue.dequeue(event));
    REQUIRE(event.kind == RealtimeMidiEvent::Kind::AllNotesOff);
}
