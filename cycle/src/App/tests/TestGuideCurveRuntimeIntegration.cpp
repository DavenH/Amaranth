#include <array>
#include <cstring>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "../EnvRasterizerServices.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/ModulationService.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../Util/CycleEnums.h"

using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;

namespace {
    constexpr int guideGroup = LayerGroups::GroupGuideCurve;
    constexpr int tableSize = GuideCurveProvider::tableSize;
    constexpr int blockSize = 256;
    constexpr float voiceLength = 0.25f;
    using Table = std::array<float, tableSize>;

    void openPreset(SingletonRepo& repo, const char* name) {
        const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(preset.existsAsFile());
        REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
    }

    Table copyTable(GuideCurveProvider& provider, int index) {
        const GuideCurveProvider::ScopedAccess access(&provider);
        const auto source = provider.getTable(index);
        REQUIRE(source.size() == tableSize);
        Table result {};
        source.copyTo({ result.data(), tableSize });
        return result;
    }

    void requireTable(GuideCurveProvider& provider, int index, const Table& expected) {
        const auto actual = copyTable(provider, index);
        REQUIRE(std::memcmp(actual.data(), expected.data(), sizeof(Table)) == 0);
    }

    Table fxOracle(Mesh& mesh) {
        FXRasterizer rasterizer(nullptr, "GuideIntegrationFxOracle");
        rasterizer.setMesh(&mesh);
        rasterizer.performUpdate(Update);
        REQUIRE(rasterizer.canRasterizeWaveform());
        REQUIRE(rasterizer.sampler().isSampleable());
        Table result {};
        Buffer<float> destination(result.data(), tableSize);
        // Preserve the legacy double-valued padding before the interval rounds to float.
        const float interval = (1.f - 2 * 0.05) / 8191.f;
        rasterizer.sampler().sampleWithInterval(destination, interval, 0.05f);
        destination.add(-0.5f);
        return result;
    }

    void prepareReferenceResources(GuideCurveResources& resources, SingletonRepo& repo) {
        auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        const auto& guides = library.getLayerGroup(guideGroup);
        REQUIRE(resources.readJSON(runtime.writeJSON(), guides.size()));
        resources.setBuffers();
        for (int index = 0; index < guides.size(); ++index) {
            resources.prepareTable(index, guides.layers[index].mesh,
                                   GuideCurveResources::Preparation::Bulk);
            requireTable(runtime, index, copyTable(resources, index));
        }
    }

    void prepareReloadedSource(SingletonRepo& repo, int globalScratchIndex) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto& settings = repo.get<Settings>("Settings");
        settings.getDocumentSetting(DocSettings::Declick) = 0;
        settings.getDocumentSetting(DocSettings::OversampleFactorRltm) = 1;
        settings.getDocumentSetting(DocSettings::OversampleFactorRend) = 1;
        for (int group : { LayerGroups::GroupPitch, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            for (auto& layer : library.getLayerGroup(group).layers) {
                layer.props->active = false;
            }
        }

        auto& scratch = library.getLayerGroup(LayerGroups::GroupScratch);
        for (int index = 0; index < scratch.size(); ++index) {
            auto* props = library.getEnvProps(LayerGroups::GroupScratch, index);
            REQUIRE(props != nullptr);
            props->active = true;
            props->global = index == globalScratchIndex;
            props->dynamic = true;
            props->tempoSync = false;
            props->logarithmic = false;
            props->scale = 1;
        }
        for (auto& layer : library.getLayerGroup(LayerGroups::GroupTime).layers) {
            layer.props->active = true;
            layer.props->scratchChan = scratch.size() - 1;
            layer.props->pos[1] = MorphPosition(0.f, 0.5f, 0.5f);
        }
        REQUIRE(library.hasAnyValidLayers(LayerGroups::GroupTime));
        // Both voices share authored layer positions; routing must not target only the source-owned voice.
        REQUIRE(repo.get<ModulationService>("ModulationService").readJSON(juce::JSON::parse(
                R"({"inputs":[200],"outputs":[400],"mappings":[],"utilities":[]})")));
        source.getUnison().resetParameters();
        source.unisonOrderChanged();
        source.controlFreqChanged();
        source.publishVoiceLengthSeconds(voiceLength);
        source.setEnvelopeMeshes(true);
        source.updateGlobality();
        source.enablementChanged();
        source.prepNewVoice();
        repo.get<AudioHub>("AudioHub").prepareToPlay(blockSize, 44100.0);
        source.prepareToPlay(blockSize, 44100.0);
        REQUIRE(source.getNumUnisonVoices() == 1);
    }

    std::unique_ptr<SynthesizerVoice> referenceVoice(SingletonRepo& repo, GuideCurveProvider* provider) {
        auto* original = repo.getGuideCurveProviderPtr();
        ScopedLambda binding([&] { repo.setGuideCurveProvider(provider); },
                             [&] { repo.setGuideCurveProvider(original); });
        auto voice = std::make_unique<SynthesizerVoice>(1, &repo);
        voice->fetchEnvelopeMeshes();
        voice->prepareUnisonVoiceCount(1);
        voice->initCycleBuffers();
        voice->prepareVoiceRasterizer();
        voice->setCurrentPlaybackSampleRate(44100.0);
        voice->enablementChanged();
        voice->prepNewVoice();
        return voice;
    }

    void startVoice(SynthesizerVoice& voice, SynthAudioSource& source) {
        voice.controllerMoved(Synthesizer::OctaveParam, 0);
        voice.setRandomSeedForTesting(9321);
        voice.startNote(60, 0.75f, source.synth.getSound(0).get(), 8192);
    }

    void prepareScratchOracle(EnvRasterizer& oracle, EnvelopeMesh* mesh) {
        REQUIRE(mesh != nullptr);
        oracle.setMesh(mesh);
        oracle.updateValue(Vertex::Red, 0.f);
        oracle.setWantOneSamplePerCycle(false);
        oracle.setLowresCurves(true);
        oracle.renderWaveformOnly(mesh);
        oracle.validateState();
        REQUIRE(oracle.sampler().isSampleable());
        oracle.setNoteOn();
    }

    juce::var presetSection(const juce::var& root, const char* key) {
        return PresetJson::property(PresetJson::property(root, "preset"), key);
    }

    juce::var jsonArray(const juce::var& object, const char* key) {
        const auto array = PresetJson::property(object, key);
        REQUIRE(array.getArray() != nullptr);
        return array;
    }

    juce::var guideLayers(const juce::var& root) {
        const auto groups = jsonArray(presetSection(root, "meshLibrary"), "groups");
        REQUIRE(groups.getArray()->size() > guideGroup);
        return jsonArray((*groups.getArray())[guideGroup], "layers");
    }

    juce::var envelopeGroup(const juce::var& root, const char* name) {
        const auto groups = PresetJson::property(presetSection(root, "envelopeProps"), "groups");
        const auto group = PresetJson::property(groups, name);
        REQUIRE(group.getDynamicObject() != nullptr);
        return group;
    }

    juce::var guidedEnvelopePreset() {
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
        REQUIRE(file.existsAsFile());
        auto root = Document::readPresetJSON(file.getFullPathName(), static_cast<int>(0xc0dedbad));
        REQUIRE(guideLayers(root).getArray()->size() == 10);
        REQUIRE(presetSection(root, "guideCurveProps").getDynamicObject() != nullptr);
        for (const char* name : { "volume", "scratch" }) {
            const auto group = envelopeGroup(root, name);
            group.getDynamicObject()->setProperty("currentLayer", 0);
            const auto layers = jsonArray(group, "layers");
            REQUIRE_FALSE(layers.getArray()->isEmpty());
            const auto mesh = PresetJson::property((*layers.getArray())[0], "mesh");
            const auto cubes = jsonArray(PresetJson::property(mesh, "mainMesh"), "cubes");
            REQUIRE_FALSE(cubes.getArray()->isEmpty());
            for (const auto& cube : *cubes.getArray()) {
                // getCompGuideCurve() uses Time: the baker adds its samples to amplitude.
                PresetJson::property(cube, "guides").getDynamicObject()->setProperty("time", 9);
                PresetJson::property(cube, "gains").getDynamicObject()->setProperty("time", 0.25);
            }
        }
        return root;
    }

    juce::var withReplacementEnvelopeGuide(const juce::var& root, int sourceIndex) {
        auto replacement = juce::JSON::parse(juce::JSON::toString(root));
        const auto layers = guideLayers(replacement);
        REQUIRE(layers.getArray()->size() > sourceIndex);
        const auto source = PresetJson::property((*layers.getArray())[sourceIndex], "mesh");
        (*layers.getArray())[9].getDynamicObject()->setProperty("mesh", source);
        return replacement;
    }

    bool openPresetRoot(Document& document, const juce::var& root) {
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            const auto text = juce::JSON::toString(root);
            const auto utf8 = text.toUTF8();
            REQUIRE(compressor.write(utf8, utf8.sizeInBytes()));
        }
        juce::MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
        return document.open(&input);
    }

    void prepareEnvelopeLoadOracle(MeshLibrary& library, GuideCurveResources& resources,
                                   const juce::var& root) {
        REQUIRE(library.readJSON(presetSection(root, "meshLibrary")));
        const auto properties = presetSection(root, "guideCurveProps");
        const auto& guides = library.getLayerGroup(guideGroup);
        if (!properties.isVoid()) {
            REQUIRE(resources.readJSON(properties, guides.size()));
        }
        resources.setBuffers();
        for (int index = 0; index < guides.size(); ++index) {
            auto* mesh = guides.layers[index].mesh;
            GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh);
            resources.prepareTable(index, mesh, GuideCurveResources::Preparation::Bulk);
        }
        const int groups[] { LayerGroups::GroupVolume, LayerGroups::GroupScratch };
        const char* names[] { "volume", "scratch" };
        for (int index = 0; index < 2; ++index) {
            const auto layers = jsonArray(envelopeGroup(root, names[index]), "layers");
            REQUIRE_FALSE(layers.getArray()->isEmpty());
            auto* mesh = library.getEnvMesh(groups[index], 0);
            REQUIRE(mesh != nullptr);
            REQUIRE(mesh->readJSON(PresetJson::property((*layers.getArray())[0], "mesh")));
        }
    }

    void configureEnvelopeLoadRasterizer(EnvRasterizer& rasterizer) {
        rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        rasterizer.setMorphPosition(MorphPosition(0.f, 0.5f, 0.5f));
        rasterizer.setWantOneSamplePerCycle(false);
        rasterizer.setToOverrideDim(false);
        rasterizer.setCalcDepthDimensions(false);
        rasterizer.setLowresCurves(false);
        rasterizer.setMode(EnvRasterizer::NormalState);
    }

    using EnvelopeSamples = std::array<float, blockSize>;

    EnvelopeSamples requireFirstEnvelopePublication(EnvRasterizer& graphic, EnvelopeMesh* mesh,
                                                    GuideCurveResources& resources) {
        // Read the document's publication before doing anything that could repair it.
        const auto published = graphic.snapshotView();
        REQUIRE(published.isSampleable());
        REQUIRE_FALSE(published.waveX().empty());
        EnvRasterizer oracle(&resources, "DocumentCompletionEnvelopeOracle");
        EnvRasterizer unguided(nullptr, "DocumentCompletionUnguidedEnvelope");
        for (auto* rasterizer : { &oracle, &unguided }) {
            configureEnvelopeLoadRasterizer(*rasterizer);
            rasterizer->renderWaveformOnly(mesh);
            REQUIRE(rasterizer->sampler().isSampleable());
        }
        const auto& expected = oracle.preparedResult().waveform;
        REQUIRE(published.waveX().size() == expected.waveX.size());
        REQUIRE(published.waveY().size() == expected.waveY.size());
        REQUIRE(published.waveX().normDiffL2(expected.waveX) < 1.0e-6f);
        REQUIRE(published.waveY().normDiffL2(expected.waveY) < 1.0e-6f);

        const auto& unguidedWaveform = unguided.preparedResult().waveform;
        const float start = juce::jmax(expected.waveX.front(), unguidedWaveform.waveX.front());
        const float end = juce::jmin(expected.waveX.back(), unguidedWaveform.waveX.back());
        REQUIRE(end > start);
        // sampleAtIntervals rejects the entire block if even one point is outside the waveform.
        ScopedAlloc<float> positions(blockSize);
        positions.ramp(start + 0.01f * (end - start), 0.98f * (end - start) / float(blockSize - 1));
        for (auto* rasterizer : { &graphic, &oracle, &unguided }) {
            REQUIRE(rasterizer->sampler().isSampleableAt(positions.front()));
            REQUIRE(rasterizer->sampler().isSampleableAt(positions.back()));
        }
        EnvelopeSamples actual {};
        EnvelopeSamples reference {};
        EnvelopeSamples withoutGuides {};
        const Buffer<float> output(actual.data(), blockSize);
        const Buffer<float> baseline(reference.data(), blockSize);
        const Buffer<float> plain(withoutGuides.data(), blockSize);
        graphic.sampler().sampleAtIntervals(positions, output);
        oracle.sampler().sampleAtIntervals(positions, baseline);
        unguided.sampler().sampleAtIntervals(positions, plain);
        REQUIRE(baseline.normL2() > 1.0e-4f);
        REQUIRE(plain.normL2() > 1.0e-4f);
        REQUIRE(output.normDiffL2(baseline) < 1.0e-6f);
        REQUIRE(baseline.normDiffL2(plain) > 1.0e-4f);
        return actual;
    }
}

TEST_CASE("Guide runtime survives Cello replacement and local global source reconstruction",
          "[cycle][guide-runtime][integration][audio][preset][lifetime]") {
    struct Fixture {
        const char* name;
        int scratchCount;
        int globalScratchIndex;
        bool guided;
    };
    const Fixture fixtures[] {
        { "Cello.cyc", 3, 1, true },
        { "31BMI.cyc", 1, 0, false },
        { "Cello.cyc", 3, 1, true }
    };
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto* provider = repo.getGuideCurveProviderPtr();
    auto* voice = dynamic_cast<SynthesizerVoice*>(source.synth.getVoice(1));
    REQUIRE(provider == &runtime);
    REQUIRE(voice != nullptr);
    juce::AudioBuffer<float> firstCello(2, 2 * blockSize);
    bool haveCello = false;

    for (const auto& fixture : fixtures) {
        INFO("preset=" << fixture.name << " local scratch count=" << fixture.scratchCount - 1);
        source.allNotesOff();
        const auto fills = runtime.preparationCount();
        const auto bakes = runtime.waveformPreparationCount();
        openPreset(repo, fixture.name);
        const int guideCount = library.getLayerGroup(guideGroup).size();
        REQUIRE(runtime.preparationCount() == fills + guideCount);
        REQUIRE(runtime.waveformPreparationCount() == bakes + guideCount);
        REQUIRE(library.getLayerGroup(LayerGroups::GroupScratch).size() == fixture.scratchCount);
        prepareReloadedSource(repo, fixture.globalScratchIndex);
        REQUIRE(repo.getGuideCurveProviderPtr() == provider);
        REQUIRE(source.synth.getVoice(1) == voice);

        GuideCurveResources resources;
        prepareReferenceResources(resources, repo);
        // The source voice predates preset loading. These real production voices capture an
        // independent authoritative provider, or no provider, only at construction/reconstruction.
        auto expectedVoice = referenceVoice(repo, &resources);
        auto unguidedVoice = referenceVoice(repo, nullptr);
        REQUIRE(repo.getGuideCurveProviderPtr() == provider);

        EnvRasterizer scratchOracle(&resources, "ReloadedGlobalScratchOracle");
        prepareScratchOracle(scratchOracle,
                library.getEnvMesh(LayerGroups::GroupScratch, fixture.globalScratchIndex));
        auto* props = library.getEnvProps(LayerGroups::GroupScratch, fixture.globalScratchIndex);
        REQUIRE(props != nullptr);
        const float delta = 1.f / 44100.f / voiceLength;
        juce::AudioBuffer<float> actual(2, blockSize);
        juce::AudioBuffer<float> expected(2, blockSize);
        juce::AudioBuffer<float> unguided(2, blockSize);
        float guideDifference = 0.f;
        for (int block = 0; block < 2; ++block) {
            CAPTURE(block);
            source.renderGlobalEnvs(blockSize);
            REQUIRE(scratchOracle.renderToBuffer(blockSize, delta, 0, *props, 1.f));
            const auto scratch = source.getScratchBuffer(fixture.globalScratchIndex);
            REQUIRE(scratch.size() == blockSize);
            REQUIRE(scratch.normL2() > 1.0e-5f);
            REQUIRE(scratch.normDiffL2(scratchOracle.getRenderBuffer()) < 1.0e-5f);
            REQUIRE(source.getScratchBuffer(fixture.globalScratchIndex == 0 ? 1 : 0).empty());
            if (block == 0) {
                // processBlock prepares global envelopes before dispatching MIDI note-on.
                for (auto* renderer : { voice, expectedVoice.get(), unguidedVoice.get() }) {
                    startVoice(*renderer, source);
                }
            }

            actual.clear();
            expected.clear();
            unguided.clear();
            voice->renderNextBlock(actual, 0, blockSize);
            expectedVoice->renderNextBlock(expected, 0, blockSize);
            unguidedVoice->renderNextBlock(unguided, 0, blockSize);
            for (int channel = 0; channel < 2; ++channel) {
                CAPTURE(channel);
                const Buffer<float> output(actual, channel);
                REQUIRE(output.normL2() > 1.0e-5f);
                REQUIRE(output.normDiffL2(Buffer<float>(expected, channel)) < 1.0e-5f);
                guideDifference += output.normDiffL2(Buffer<float>(unguided, channel));
                const Buffer<float> saved(firstCello.getWritePointer(channel) + block * blockSize, blockSize);
                if (fixture.guided && haveCello) {
                    REQUIRE(output.normDiffL2(saved) < 1.0e-5f);
                } else if (fixture.guided) {
                    output.copyTo(saved);
                }
            }
        }
        if (fixture.guided) {
            REQUIRE(guideDifference > 1.0e-3f);
            haveCello = true;
        }
        voice->stop(false);
        expectedVoice->stop(false);
        unguidedVoice->stop(false);
        REQUIRE(repo.getGuideCurveProviderPtr() == provider);
    }
}

TEST_CASE("Guide panel submits two changed FX waveforms with one fill and no owner bake per edit",
          "[cycle][guide-runtime][integration][ui][preparation][complexity]") {
    for (int unrelated : { 0, 64 }) {
        DYNAMIC_SECTION("unrelated guide layers=" << unrelated) {
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            openPreset(repo, "Cello.cyc");
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
            auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
            ScopedFunction<GuideCurvePanel> clientLock(
                    &panel, &GuideCurvePanel::enterClientLock, &GuideCurvePanel::exitClientLock);
            for (int index = 0; index < unrelated; ++index) {
                library.addLayer(guideGroup);
            }
            panel.rasterizeAllTables();
            library.setCurrentIndex(guideGroup, 0);
            auto* mesh = panel.getCurrentMesh();
            REQUIRE(mesh == library.getCurrentMesh(guideGroup));
            REQUIRE(mesh != nullptr);
            REQUIRE(mesh->getNumVerts() == 6);
            const auto untouched = copyTable(runtime, 9);
            auto previous = copyTable(runtime, 0);
            const auto properties = juce::JSON::toString(runtime.writeJSON());
            auto* storage = runtime.getTable(0).get();

            for (float amplitude : { 0.23f, 0.77f }) {
                CAPTURE(amplitude);
                const auto fills = runtime.preparationCount();
                const auto bakes = runtime.waveformPreparationCount();
                const auto decodes = Mesh::getJsonReadCount();
                mesh->getVerts()[1]->values[Vertex::Amp] = amplitude;
                panel.rasterizeTable();
                REQUIRE(runtime.preparationCount() == fills + 1);
                REQUIRE(runtime.waveformPreparationCount() == bakes);
                REQUIRE(Mesh::getJsonReadCount() == decodes);
                REQUIRE(runtime.getTable(0).get() == storage);
                const auto expected = fxOracle(*mesh);
                REQUIRE(expected != previous);
                requireTable(runtime, 0, expected);
                requireTable(runtime, 9, untouched);
                REQUIRE(runtime.getTableDensity(0) == mesh->getNumVerts());
                REQUIRE(juce::JSON::toString(runtime.writeJSON()) == properties);
                REQUIRE(repo.getGuideCurveProviderPtr() == &runtime);
                previous = expected;
            }
        }
    }
}

TEST_CASE("Guide panel preview A B cancel retains the last filled table until an explicit refill",
          "[cycle][guide-runtime][integration][ui][preview][density][characterization]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    openPreset(repo, "Cello.cyc");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    ScopedFunction<GuideCurvePanel> clientLock(
            &panel, &GuideCurvePanel::enterClientLock, &GuideCurvePanel::exitClientLock);
    library.setCurrentIndex(guideGroup, 0);
    auto* durable = library.getCurrentMesh(guideGroup);
    auto* previewA = library.getMesh(guideGroup, 1);
    auto* previewB = library.getMesh(guideGroup, 2);
    REQUIRE(durable != nullptr);
    REQUIRE(previewA != nullptr);
    REQUIRE(previewB != nullptr);
    REQUIRE(durable->getNumVerts() == 6);
    REQUIRE(previewA->getNumVerts() == 2);
    REQUIRE(previewB->getNumVerts() == 78);
    const auto original = fxOracle(*durable);
    const auto tableA = fxOracle(*previewA);
    const auto tableB = fxOracle(*previewB);
    REQUIRE(original != tableA);
    REQUIRE(tableA != tableB);
    REQUIRE(original != tableB);
    requireTable(runtime, 0, original);
    const auto untouched = copyTable(runtime, 9);
    const auto properties = juce::JSON::toString(runtime.writeJSON());
    const auto fills = runtime.preparationCount();
    const auto bakes = runtime.waveformPreparationCount();

    {
        panel.prepareForPopup();
        ScopedLambda preview([&] { panel.previewMesh(previewA); },
                             [&] {
                                 panel.previewMeshEnded(durable);
                                 panel.retirePreview();
                             });
        REQUIRE(panel.getCurrentMesh() == previewA);
        requireTable(runtime, 0, original);
        REQUIRE(runtime.preparationCount() == fills);
        REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());
        panel.rasterizeTable();
        requireTable(runtime, 0, tableA);
        REQUIRE(runtime.preparationCount() == fills + 1);
        REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());

        panel.previewMesh(previewB);
        REQUIRE(panel.getCurrentMesh() == previewB);
        requireTable(runtime, 0, tableA);
        REQUIRE(runtime.preparationCount() == fills + 1);
        REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());
        panel.rasterizeTable();
        requireTable(runtime, 0, tableB);
        REQUIRE(runtime.preparationCount() == fills + 2);
        REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());
    }

    REQUIRE(panel.getCurrentMesh() == durable);
    REQUIRE(library.getCurrentMesh(guideGroup) == durable);
    REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());
    requireTable(runtime, 0, tableB);
    REQUIRE(runtime.preparationCount() == fills + 2);
    REQUIRE(runtime.waveformPreparationCount() == bakes);
    panel.rasterizeTable();
    requireTable(runtime, 0, original);
    requireTable(runtime, 9, untouched);
    REQUIRE(runtime.preparationCount() == fills + 3);
    REQUIRE(runtime.waveformPreparationCount() == bakes);
    REQUIRE(juce::JSON::toString(runtime.writeJSON()) == properties);
    REQUIRE(repo.getGuideCurveProviderPtr() == &runtime);
}

TEST_CASE("Document completion publishes restored envelopes only after guide tables are prepared",
          "[cycle][guide-runtime][integration][ui][document][envelope][regression]") {
    const auto first = guidedEnvelopePreset();
    auto second = withReplacementEnvelopeGuide(first, 0);
    const auto parameters = jsonArray(presetSection(second, "guideCurveProps"), "guides");
    REQUIRE(parameters.getArray()->size() == 10);
    (*parameters.getArray())[9].getDynamicObject()->setProperty("noiseSeed", 73);
    presetSection(second, "envelopeProps").getDynamicObject()->setProperty(
            "currentGroup", LayerGroups::GroupScratch);
    auto absent = withReplacementEnvelopeGuide(second, 8);
    PresetJson::property(absent, "preset").getDynamicObject()->removeProperty("guideCurveProps");
    const juce::var roots[] { first, second, absent };

    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& document = repo.get<Document>("Document");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    auto* provider = repo.getGuideCurveProviderPtr();
    REQUIRE(provider == &runtime);
    EnvRasterizer* graphics[] {
        &repo.get<EnvVolumeRast>("EnvVolumeRast").get(),
        &repo.get<EnvScratchRast>("EnvScratchRast").get()
    };
    for (auto* graphic : graphics) {
        configureEnvelopeLoadRasterizer(*graphic);
    }
    const int groups[] { LayerGroups::GroupVolume, LayerGroups::GroupScratch };
    GuideCurveResources resources;
    std::array<EnvelopeSamples, 2> previous {};
    Table previousGuide {};

    for (int phase = 0; phase < 3; ++phase) {
        INFO("document phase=" << phase << " (A, B, absent-guide carry)");
        MeshLibrary oracleLibrary(nullptr);
        prepareEnvelopeLoadOracle(oracleLibrary, resources, roots[phase]);
        const auto expectedGuide = copyTable(resources, 9);
        if (phase > 0) {
            REQUIRE(expectedGuide != previousGuide);
        }
        const auto fills = runtime.preparationCount();
        const auto bakes = runtime.waveformPreparationCount();
        // Slot 9 is outside the runtime's initial bound entries. The old synchronous
        // Envelope2D codec consumed its recreated, unbound table before load completion.
        REQUIRE(openPresetRoot(document, roots[phase]));
        REQUIRE(repo.getGuideCurveProviderPtr() == provider);
        REQUIRE(runtime.preparationCount() == fills + 10);
        REQUIRE(runtime.waveformPreparationCount() == bakes + 10);
        requireTable(runtime, 9, expectedGuide);
        REQUIRE(juce::JSON::toString(runtime.writeJSON())
                == juce::JSON::toString(resources.writeJSON()));
        if (phase > 0) {
            REQUIRE(runtime.parameters(9).seed == 73);
        }
        for (int index = 0; index < 2; ++index) {
            INFO("published envelope group=" << groups[index]);
            REQUIRE(graphics[index]->getCurrentMesh() == library.getCurrentEnvMesh(groups[index]));
            auto samples = requireFirstEnvelopePublication(
                    *graphics[index], oracleLibrary.getEnvMesh(groups[index], 0), resources);
            if (phase > 0) {
                const Buffer<float> current(samples.data(), blockSize);
                const Buffer<float> prior(previous[index].data(), blockSize);
                REQUIRE(current.normDiffL2(prior) > 1.0e-4f);
            }
            previous[index] = samples;
        }
        previousGuide = expectedGuide;
    }
}
