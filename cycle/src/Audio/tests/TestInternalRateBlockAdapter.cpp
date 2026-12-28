#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Audio/CycleDsp/InternalRateBlockAdapter.h>

using CycleDsp::InternalRateBlockAdapter;

TEST_CASE("Internal-rate MIDI carry is consumed exactly once", "[cycle][audio][midi]") {
    InternalRateBlockAdapter adapter;
    adapter.prepare(192000.0);

    juce::MidiBuffer source;
    juce::MidiBuffer converted;

    REQUIRE(adapter.convertBlock(1, source, converted) == 1);
    REQUIRE(converted.isEmpty());

    source.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), 0);
    REQUIRE(adapter.convertBlock(1, source, converted) == 0);
    REQUIRE(converted.isEmpty());

    source.clear();
    source.addEvent(juce::MidiMessage::controllerEvent(1, 1, 96), 0);
    REQUIRE(adapter.convertBlock(1, source, converted) == 0);
    REQUIRE(converted.isEmpty());

    source.clear();
    REQUIRE(adapter.convertBlock(1, source, converted) == 0);
    REQUIRE(converted.isEmpty());

    REQUIRE(adapter.convertBlock(1, source, converted) == 1);
    REQUIRE(converted.getNumEvents() == 2);

    juce::Array<juce::MidiMessage> messages;
    for (const juce::MidiMessageMetadata metadata : converted) {
        messages.add(metadata.getMessage());
    }

    REQUIRE(messages[0].isNoteOn());
    REQUIRE(messages[0].getNoteNumber() == 60);
    REQUIRE(messages[1].isController());
    REQUIRE(messages[1].getControllerNumber() == 1);

    REQUIRE(adapter.convertBlock(1, source, converted) == 0);
    REQUIRE(converted.isEmpty());

    while (adapter.convertBlock(1, source, converted) == 0) {
        REQUIRE(converted.isEmpty());
    }
    REQUIRE(converted.isEmpty());
}

TEST_CASE("Internal-rate blocks preserve envelope time and MIDI positions", "[cycle][audio][midi][scratch]") {
    InternalRateBlockAdapter adapter;
    adapter.prepare(48000.0);

    constexpr int outputBlockSize = 127;
    constexpr int outputSamples = 48000;
    int convertedSamples = 0;
    double globalScratchProgress = 0.0;
    juce::MidiBuffer emptyMidi;
    juce::MidiBuffer converted;

    for (int startSample = 0; startSample < outputSamples; startSample += outputBlockSize) {
        int blockSamples = juce::jmin(outputBlockSize, outputSamples - startSample);
        int internalSamples = adapter.convertBlock(blockSamples, emptyMidi, converted);
        convertedSamples += internalSamples;
        globalScratchProgress += double(internalSamples) / InternalRateBlockAdapter::internalSampleRate;
    }

    REQUIRE(converted.isEmpty());
    REQUIRE(convertedSamples == int(InternalRateBlockAdapter::internalSampleRate));
    REQUIRE(globalScratchProgress == Catch::Approx(1.0));

    adapter.prepare(48000.0);
    juce::MidiBuffer positionedMidi;
    positionedMidi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.5f), 10);

    REQUIRE(adapter.convertBlock(outputBlockSize, positionedMidi, converted) == 117);
    REQUIRE(converted.getNumEvents() == 1);
    REQUIRE((*converted.begin()).samplePosition == 9);
}

TEST_CASE("Internal-rate block timing is available without MIDI translation",
        "[cycle][audio][internal-rate]") {
    InternalRateBlockAdapter adapter;
    adapter.prepare(48000.0);

    REQUIRE(adapter.convertSampleOffset(10) == 9);
    REQUIRE(adapter.convertBlockSize(127) == 117);
    REQUIRE(adapter.convertBlockSize(127) == 117);
    REQUIRE(adapter.convertBlockSize(127) == 117);
    REQUIRE(adapter.convertBlockSize(127) == 116);
}

TEST_CASE("Internal-rate capacity queries preserve elapsed conversion and MIDI timing",
          "[cycle][audio][internal-rate][internal-rate-capacity]") {
    struct Configuration {
        double rate;
        int hostBlock;
        int bound;
        double ratio;
    };
    const Configuration configurations[] {
        { 8000.0, 512, 2823, 5.5125 }, { 44100.0, 127, 127, 1.0 },
        { 48000.0, 127, 117, 0.91875 }
    };
    InternalRateBlockAdapter queried;
    InternalRateBlockAdapter uninterrupted;
    for (const auto& configuration : configurations) {
        CAPTURE(configuration.rate, configuration.hostBlock);
        queried.prepare(configuration.rate);
        uninterrupted.prepare(configuration.rate);
        const auto& capacity = queried;
        REQUIRE(capacity.internalSamplesPerOutputSample() == Catch::Approx(configuration.ratio));
        REQUIRE(capacity.maximumBlockSize(0) == 0);
        int convertedSamples {};
        int midiEvents {};
        const int outputSamples = int(configuration.rate);
        for (int offset = 0; offset < outputSamples; offset += configuration.hostBlock) {
            const int count = juce::jmin(configuration.hostBlock, outputSamples - offset);
            REQUIRE(capacity.maximumBlockSize(configuration.hostBlock) == configuration.bound);
            REQUIRE(capacity.maximumBlockSize(configuration.hostBlock) == configuration.bound);
            juce::MidiBuffer input;
            juce::MidiBuffer actual;
            juce::MidiBuffer expected;
            if (offset == 0) {
                input.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), count / 2);
            }
            const int size = queried.convertBlock(count, input, actual);
            REQUIRE(size == uninterrupted.convertBlock(count, input, expected));
            REQUIRE(size >= 0);
            REQUIRE(size <= capacity.maximumBlockSize(count));
            REQUIRE(actual.getNumEvents() == expected.getNumEvents());
            for (const auto event : actual) {
                REQUIRE(event.getMessage().isNoteOn());
                REQUIRE(event.getMessage().getNoteNumber() == 60);
                REQUIRE(event.samplePosition == queried.convertSampleOffset(count / 2));
                ++midiEvents;
            }
            convertedSamples += size;
        }
        REQUIRE(convertedSamples == 44100);
        REQUIRE(midiEvents == 1);
    }
}
