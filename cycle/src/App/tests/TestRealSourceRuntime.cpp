#include <cmath>
#include <cstdlib>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Curve.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/HeadlessRealSource.h"

static_assert(!std::is_base_of_v<juce::Component, SynthAudioSource>);
static_assert(!std::is_base_of_v<juce::Component, SynthesizerVoice>);
static_assert(!std::is_base_of_v<juce::Component, GuideCurveRuntime>);
static_assert(!std::is_base_of_v<juce::Component, OscillatorLayerState>);

namespace {
    using namespace RealSourceTestSupport;

    void requireStoppedVoiceTail(SynthAudioSource& source) {
        source.allNotesOff();
        for (int index = 0; index < source.synth.getNumVoices(); ++index) {
            REQUIRE_FALSE(source.synth.getVoice(index)->isVoiceActive());
        }
        juce::AudioSampleBuffer tail(2, blockSize);
        juce::MidiBuffer midi;
        float tailEnergy {};
        for (int block = 0; block < 32; ++block) {
            source.processBlock(tail, midi);
            const float energy = Buffer<float>(tail).normL2();
            REQUIRE(std::isfinite(energy));
            tailEnergy += energy;
        }
        REQUIRE(tailEnergy > 0.f);
    }

    void requireFrozenCase(const char* name) {
        const auto oracle = readOracle();
        const auto expected = PresetJson::property(oracle, name);
        REQUIRE(expected.getDynamicObject() != nullptr);
        const auto input = PresetJson::property(expected, "input");
        HeadlessRealSource runtime(input);
        runtime.load(input);
        REQUIRE(runtime.source->getVoiceSeedSalt() == PresetJson::intProperty(input, "seedSalt"));
        compareTrace(captureConfiguration(runtime.repo), PresetJson::property(input, "configuration"));
        REQUIRE(input.hasProperty("initialModWheel"));
        prepareSource(runtime.repo, PresetJson::doubleProperty(input, "sampleRate"),
                      PresetJson::intProperty(input, "initialModWheel"));
        const auto actual = renderTrace(runtime.repo);
        if (const char* output = std::getenv("AMARANTH_REAL_SOURCE_ACTUAL_DIRECTORY")) {
            const auto file = juce::File(juce::String::fromUTF8(output))
                    .getChildFile(juce::String(name).replaceCharacter('/', '-') + ".json");
            REQUIRE_FALSE(file.existsAsFile());
            REQUIRE(file.replaceWithText(juce::JSON::toString(actual)));
        }
        compareTrace(actual, PresetJson::property(expected, "trace"));
        const auto checkpoints = PresetJson::property(actual, "checkpoints");
        REQUIRE(checkpoints.getArray() != nullptr);
        REQUIRE(PresetJson::doubleProperty(checkpoints[4], "gain") == double(0.35f));
        REQUIRE(PresetJson::doubleProperty(checkpoints[7], "gain") == double(0.65f));
        REQUIRE(PresetJson::doubleProperty(checkpoints[9], "length") == double(0.125f));
        // The original final checkpoint retains note 60; explicit stopping is a separate contract.
        const auto lastNotes = PresetJson::property(checkpoints.getArray()->getLast(), "notes");
        REQUIRE(lastNotes.getArray() != nullptr);
        REQUIRE_FALSE(lastNotes.getArray()->contains(juce::var(64)));
        REQUIRE_FALSE(lastNotes.getArray()->contains(juce::var(67)));
        requireStoppedVoiceTail(*runtime.source);
    }

    void requireNoModelWork(const MeshOperationDiagnostics::Counts& before,
                            const MeshOperationDiagnostics::Counts& after) {
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }
}

TEST_CASE("Real source filter processBlock matches original at 44100", "[cycle][real-source-runtime][parity]") {
    requireFrozenCase("Epiano2.cyc/filter/44100");
}

TEST_CASE("Real source filter processBlock matches original at 48000", "[cycle][real-source-runtime][parity]") {
    requireFrozenCase("Epiano2.cyc/filter/48000");
}

TEST_CASE("Real source unison processBlock matches original at 44100", "[cycle][real-source-runtime][parity]") {
    requireFrozenCase("Epiano2.cyc/unison/44100");
}

TEST_CASE("Real source unison processBlock matches original at 48000", "[cycle][real-source-runtime][parity]") {
    requireFrozenCase("Epiano2.cyc/unison/48000");
}

TEST_CASE("Headless real source constructs and tears down complete collaborator lifetimes",
          "[cycle][real-source-runtime][lifecycle]") {
    const auto input = HeadlessRealSource::smokeInput();
    auto* messages = juce::MessageManager::getInstanceWithoutCreating();
    for (int salt : { 0, 37, 103 }) {
        input.getDynamicObject()->setProperty("seedSalt", salt);
        {
            HeadlessRealSource runtime(input);
            REQUIRE(runtime.source->getVoiceSeedSalt() == salt);
            REQUIRE(runtime.source->synth.getNumVoices() == 12);
            REQUIRE(runtime.source->synth.getNumSounds() == 1);
            REQUIRE(runtime.repo.getGuideCurveProviderPtr() == runtime.guides.get());
            for (int index = 0; index < runtime.source->synth.getNumVoices(); ++index) {
                REQUIRE(dynamic_cast<SynthesizerVoice*>(runtime.source->synth.getVoice(index)) != nullptr);
            }
            runtime.load(input);
            prepareSource(runtime.repo, 44100.0, PresetJson::intProperty(input, "initialModWheel"));
            juce::AudioSampleBuffer audio(2, blockSize);
            juce::MidiBuffer midi;
            runtime.source->processBlock(audio, midi);
            REQUIRE(Buffer<float>(audio).normL2() == 0.f);
            REQUIRE(runtime.source->getIrModeller().getConvBufferSize() > 0);
        }
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messages);
        REQUIRE(Curve::table == nullptr);
    }
}

TEST_CASE("Real source live control work does not grow with unrelated guide resources",
          "[cycle][real-source-runtime][complexity]") {
    REQUIRE(MeshOperationDiagnostics::enabled());
    const auto input = HeadlessRealSource::smokeInput();
    for (int extra : { 0, 64 }) {
        HeadlessRealSource runtime(input);
        runtime.load(input);
        for (int index = 0; index < extra; ++index) {
            runtime.library.addLayer(LayerGroups::GroupGuideCurve);
        }
        runtime.guides->prepareAllTables();
        prepareSource(runtime.repo, 44100.0, PresetJson::intProperty(input, "initialModWheel"));
        juce::AudioSampleBuffer audio(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), 17);
        runtime.source->processBlock(audio, midi);
        REQUIRE(runtime.source->synth.getVoice(0)->isVoiceActive());
        midi.clear();
        const auto before = MeshOperationDiagnostics::counts();
        const auto reads = Mesh::getJsonReadCount();
        const auto fills = runtime.guides->preparationCount();
        const auto bakes = runtime.guides->waveformPreparationCount();
        for (float target : { 0.35f, 0.65f }) {
            runtime.source->paramChanged(Synthesizer::SpeedParam, target);
            runtime.source->paramChanged(Synthesizer::VolumeParam, target);
            runtime.source->processBlock(audio, midi);
        }
        runtime.source->publishVoiceLengthSeconds(0.125f);
        requireNoModelWork(before, MeshOperationDiagnostics::counts());
        REQUIRE(Mesh::getJsonReadCount() == reads);
        REQUIRE(runtime.guides->preparationCount() == fills);
        REQUIRE(runtime.guides->waveformPreparationCount() == bakes);
    }
}
