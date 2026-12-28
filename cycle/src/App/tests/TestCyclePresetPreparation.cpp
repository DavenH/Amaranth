#include <array>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>


#include "Support/ColdBootstrapTestHome.h"
#include "Support/PresetPreparationCostProof.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleMorphDocument.h"
#include "../CycleLayerGroups.h"
#include "../CycleEffectMeshDefaults.h"
#include "../CyclePresetPreparation.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Util/CycleEnums.h"

namespace PresetPreparationSampleProof {
  #if defined(_MSC_VER)
    __declspec(noinline)
  #elif defined(__GNUC__)
    __attribute__((noinline))
  #endif
    void mark(const char* phase) {
        juce::ignoreUnused(phase);
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }
}

namespace {

    void requireHeadless() {
      #if CYCLE_PREPARATION_HEADLESS
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
      #endif
    }

    struct Engine {
        Engine() {
            requireHeadless();
            engine.initialiseCold(1);
            engine.audioSource().synth.handleController(1, Synthesizer::ModWheel, 32);
        }

        ColdBootstrapProof::PrivateHome home;
        CycleEngineBootstrap engine;
    };

    void requireNoCopiesOrSerialization(const MeshOperationDiagnostics::Counts& before) {
        PresetPreparationProof::requireMeshDiagnostics();
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.vertexCopies == before.vertexCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }

    juce::File beforeRun() {
        const char* path = std::getenv("AMARANTH_PRESET_PREPARATION_BEFORE");
        if (path == nullptr) {
            SKIP("Supply the frozen synchronous-command model-44100-first directory");
        }
        const juce::File directory(juce::String::fromUTF8(path));
        REQUIRE(directory.isDirectory());
        return directory.getChildFile("observations");
    }

    juce::var read(const juce::File& file) {
        REQUIRE(file.existsAsFile());
        const auto value = juce::JSON::parse(file);
        REQUIRE(value.getDynamicObject() != nullptr);
        return value;
    }

    juce::var librarySection(const juce::var& root) {
        return PresetJson::property(PresetJson::property(root, "preset"), "meshLibrary");
    }

    std::vector<PitchFrame> periodReference(PitchedSample& sample, MeshLibrary& library, FXRasterizer& rasterizer) {
        sample.createPeriodsFromEnv(library, &rasterizer);
        return sample.periods;
    }

    void requirePeriods(const PitchedSample& sample, const std::vector<PitchFrame>& reference) {
        REQUIRE(sample.periods.size() == reference.size());
        for (std::size_t index = 0; index < reference.size(); ++index) {
            REQUIRE(sample.periods[index].sampleOffset == reference[index].sampleOffset);
            REQUIRE(sample.periods[index].period == reference[index].period);
            REQUIRE(sample.periods[index].atonal == reference[index].atonal);
        }
    }
}

TEST_CASE("Native preparation phases retain real cold configuration without implicit activation",
          "[cycle][preset-preparation][headless]") {
    PresetPreparationProof::requireMeshDiagnostics();
    Engine fixture;
    auto& repo = fixture.engine.repository();
    auto& hub = repo.get<AudioHub>("AudioHub");
    auto& guides = fixture.engine.guideRuntime();
    hub.prepareToPlay(256, 48000.0);
    const auto guideFills = guides.preparationCount();
    const auto guideBakes = guides.waveformPreparationCount();
    const auto work = MeshOperationDiagnostics::counts();
    CyclePresetPreparation preparation(repo);
    preparation.migrateEffectMeshPadding();
    preparation.prepareVoices();
    preparation.validateScratchRoutes();
    preparation.prepareEffectMeshes();
    preparation.prepareSamplePitchPeriods();
    preparation.rebuildLayerDependencies();
    REQUIRE(hub.getAudioSourceProcessor() == nullptr);
    REQUIRE(hub.getSampleRate() == 48000.0);
    REQUIRE(fixture.engine.audioSource().getLastModLevel() == 32 / 127.f);
    REQUIRE(guides.preparationCount() == guideFills);
    REQUIRE(guides.waveformPreparationCount() == guideBakes);
    requireNoCopiesOrSerialization(work);
    requireHeadless();
}

TEST_CASE("Native model-only migration matches actual original effect geometry before UI dependent stages",
          "[cycle][preset-preparation][parity]") {
    const auto directory = beforeRun();
    PresetPreparationProof::requireMeshDiagnostics();
    for (const char* label : { "default", "A1", "B", "A2" }) {
        Engine fixture;
        auto& repo = fixture.engine.repository();
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        const auto input = read(directory.getChildFile(juce::String("load-") + label + "-input.json"));
        const auto returned = read(directory.getChildFile(juce::String("load-") + label + "-returned.json"));
        REQUIRE(library.readJSON(librarySection(input)));
        MeshLibrary expected(nullptr);
        REQUIRE(expected.readJSON(librarySection(PresetJson::property(returned, "preset"))));
        const auto before = MeshOperationDiagnostics::counts();
        CyclePresetPreparation preparation(repo);
        preparation.migrateEffectMeshPadding();
        requireNoCopiesOrSerialization(before);
        for (int group : { LayerGroups::GroupWaveshaper, LayerGroups::GroupIrModeller }) {
            const auto& actualGroup = library.getLayerGroup(group);
            const auto& expectedGroup = expected.getLayerGroup(group);
            REQUIRE(actualGroup.size() == expectedGroup.size());
            for (int index = 0; index < actualGroup.size(); ++index) {
                REQUIRE(juce::JSON::toString(actualGroup.layers[index].mesh->writeJSON())
                        == juce::JSON::toString(expectedGroup.layers[index].mesh->writeJSON()));
            }
        }
        // Only the effect mesh phase is compared: no substitute MorphPanel codec or full native preset claim.
        requireHeadless();
    }
}

TEST_CASE("Scratch cleanup preserves negative routes and rebuilds actual dependency membership",
          "[cycle][preset-preparation][scratch][complexity]") {
    PresetPreparationProof::requireMeshDiagnostics();
    for (int unrelated : { 0, 64 }) {
        Engine fixture;
        auto& repo = fixture.engine.repository();
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
        const int count = library.getLayerGroup(LayerGroups::GroupScratch).size();
        REQUIRE(count > 0);
        for (int index = 0; index < unrelated; ++index) {
            library.addLayer(LayerGroups::GroupGuideCurve);
        }
        auto* time = library.getProps(LayerGroups::GroupTime, 0);
        auto* magnitude = library.getProps(LayerGroups::GroupSpect, 0);
        auto* phase = library.getProps(LayerGroups::GroupPhase, 0);
        time->scratchChan = count;
        magnitude->scratchChan = count - 1;
        phase->scratchChan = -2;
        const auto work = MeshOperationDiagnostics::counts();
        REQUIRE_FALSE(layers.validateSpectralScratchChannels());
        REQUIRE(layers.validateTimeScratchChannels());
        REQUIRE(time->scratchChan == CommonEnums::Null);
        REQUIRE(magnitude->scratchChan == count - 1);
        REQUIRE(phase->scratchChan == -2);
        CyclePresetPreparation preparation(repo);
        preparation.validateScratchRoutes();
        preparation.rebuildLayerDependencies();
        const auto& sources = library.getLayerGroup(LayerGroups::GroupScratch).sources;
        REQUIRE(sources.at(count - 1).contains(LayerGroups::GroupSpect));
        REQUIRE(sources.at(-2).contains(LayerGroups::GroupPhase));
        REQUIRE_FALSE(layers.validateTimeScratchChannels());
        magnitude->scratchChan = count + 8;
        REQUIRE(layers.validateSpectralScratchChannels());
        REQUIRE(magnitude->scratchChan == CommonEnums::Null);
        requireNoCopiesOrSerialization(work);
        requireHeadless();
    }
}

TEST_CASE("Effect binding retains the original callers distinct missing mesh contracts",
          "[cycle][preset-preparation][effects]") {
    Engine fixture;
    auto& repo = fixture.engine.repository();
    auto& layer = repo.get<MeshLibrary>("MeshLibrary").getCurrentLayer(LayerGroups::GroupWaveshaper);
    auto& effect = fixture.engine.audioSource().getWaveshaper();
    REQUIRE(effect.rasterizer().sampler().isSampleable());
    CyclePresetPreparation preparation(repo);
    {
        const juce::ScopedValueSetter<Mesh*> absent(layer.mesh, nullptr);
        preparation.prepareEffectMeshes();
        REQUIRE(effect.rasterizer().sampler().isSampleable());
        preparation.prepareEffectMeshes(CyclePresetPreparation::MissingEffectMesh::ClearBinding);
        REQUIRE_FALSE(effect.rasterizer().sampler().isSampleable());
    }
    preparation.prepareEffectMeshes();
    REQUIRE(effect.rasterizer().sampler().isSampleable());
    REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
    requireHeadless();
}

TEST_CASE("Effect padding migrates raw domains once and retains IR amplitude",
          "[cycle][preset-preparation][padding]") {
    Mesh waveshaper;
    Mesh ir;
    for (auto* mesh : { &waveshaper, &ir }) {
        mesh->addVertex(new Vertex(0.f, 0.f));
        mesh->addVertex(new Vertex(1.f, 1.f));
    }
    CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(&waveshaper);
    CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(&ir);
    REQUIRE(waveshaper.getVerts()[0]->values[Vertex::Phase] == 0.125f);
    REQUIRE(waveshaper.getVerts()[1]->values[Vertex::Phase] == 0.875f);
    REQUIRE(waveshaper.getVerts()[0]->values[Vertex::Amp] == 0.125f);
    REQUIRE(waveshaper.getVerts()[1]->values[Vertex::Amp] == 0.875f);
    REQUIRE(ir.getVerts()[0]->values[Vertex::Phase] == 0.0625f);
    REQUIRE(ir.getVerts()[1]->values[Vertex::Phase] == 1.f);
    REQUIRE(ir.getVerts()[0]->values[Vertex::Amp] == 0.f);
    REQUIRE(ir.getVerts()[1]->values[Vertex::Amp] == 1.f);
    const auto firstWaveshaper = juce::JSON::toString(waveshaper.writeJSON());
    const auto firstIr = juce::JSON::toString(ir.writeJSON());
    CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(&waveshaper);
    CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(&ir);
    REQUIRE(juce::JSON::toString(waveshaper.writeJSON()) == firstWaveshaper);
    REQUIRE(juce::JSON::toString(ir.writeJSON()) == firstIr);
    CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(nullptr);
    CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(nullptr);
}

TEST_CASE("Loaded sample phase exactly delegates three distinct period rebuilds and one current update",
          "[cycle][preset-preparation][samples]") {
    Engine fixture;
    auto& repo = fixture.engine.repository();
    auto& samples = repo.get<Multisample>("Multisample");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    juce::Array<juce::var> entries;
    const std::array<int, 4> boundaries { 0, 60, 80, 128 };
    for (int index = 0; index < 3; ++index) {
        const auto file = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                .getChildFile("pitch-proof-" + juce::String(index) + ".wav");
        juce::AudioBuffer<float> audio(1, 8192 + index * 2048);
        Buffer<float>(audio, 0).set(0.25f);
        juce::WavAudioFormat format;
        auto stream = file.createOutputStream();
        REQUIRE(stream != nullptr);
        std::unique_ptr<juce::AudioFormatWriter> writer(
                format.createWriterFor(stream.release(), 44100.0, 1, 16, {}, 0));
        REQUIRE(writer != nullptr);
        REQUIRE(writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()));
        writer.reset();
        auto entry = PresetJson::object();
        entry->setProperty("path", file.getFullPathName());
        entry->setProperty("fundNote", 48 + index * 12);
        entry->setProperty("meshLayerIndex", index);
        entry->setProperty("midiStart", boundaries[index]);
        entry->setProperty("midiEnd", boundaries[index + 1]);
        entry->setProperty("velStart", 0.0);
        entry->setProperty("velEnd", 1.0);
        entries.add(PresetJson::toVar(entry));
    }
    auto input = PresetJson::object();
    input->setProperty("samples", juce::var(entries));
    REQUIRE(samples.readJSON(PresetJson::toVar(input)));
    REQUIRE(samples.size() == 3);
    std::array<PitchedSample*, 3> targets {};
    for (int index = 0; index < 3; ++index) {
        targets[index] = samples.getSampleAt(index);
        REQUIRE(targets[index] != nullptr);
        REQUIRE(targets[index]->meshLayerIndex == index);
        auto* mesh = targets[index]->getMesh(library);
        REQUIRE(mesh != nullptr);
        const float height = 0.4f + static_cast<float>(index) * 0.1f;
        mesh->addVertex(new Vertex(0.f, height));
        mesh->addVertex(new Vertex(1.f, height));
    }
    fixture.engine.morphDocument().setValue(Vertex::Red, 0.2f);
    samples.performUpdate(Update);
    REQUIRE(samples.getCurrentSample() == targets[0]);
    fixture.engine.morphDocument().setValue(Vertex::Red, 0.7f);
    auto& rasterizer = repo.get<FXRasterizer>("EnvWavePitchRast");
    PresetPreparationSampleProof::mark("samples/reference");
    // Independent domain references call the unchanged generator, not a copied preparation loop.
    const std::array<std::vector<PitchFrame>, 3> reference {
            periodReference(*targets[0], library, rasterizer),
            periodReference(*targets[1], library, rasterizer),
            periodReference(*targets[2], library, rasterizer) };
    for (const auto& frames : reference) {
        REQUIRE(frames.size() > 1);
    }
    REQUIRE(reference[0].front().period != reference[1].front().period);
    REQUIRE(reference[1].front().period != reference[2].front().period);
    for (auto* sample : targets) {
        sample->resetPeriods();
    }
    auto& loaded = repo.get<Settings>("Settings").getGlobalSetting(AppSettings::WaveLoaded);
    loaded = false;
    CyclePresetPreparation preparation(repo);
    PresetPreparationSampleProof::mark("samples/unloaded");
    preparation.prepareSamplePitchPeriods();
    for (auto* sample : targets) {
        REQUIRE(sample->periods.empty());
    }
    REQUIRE(samples.getCurrentSample() == targets[0]);
    loaded = true;
    PresetPreparationSampleProof::mark("samples/loaded-first");
    preparation.prepareSamplePitchPeriods();
    for (int index = 0; index < 3; ++index) {
        requirePeriods(*targets[index], reference[index]);
    }
    REQUIRE(samples.getCurrentSample() == targets[2]);
    PresetPreparationSampleProof::mark("samples/loaded-repeat");
    preparation.prepareSamplePitchPeriods();
    for (int index = 0; index < 3; ++index) {
        requirePeriods(*targets[index], reference[index]);
    }
    REQUIRE(samples.getCurrentSample() == targets[2]);
    REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
    requireHeadless();
    PresetPreparationSampleProof::mark("samples/complete");
}
