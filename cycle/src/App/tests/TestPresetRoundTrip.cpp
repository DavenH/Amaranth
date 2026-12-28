#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <App/Doc/Document.h>
#include <App/Doc/DocumentDetails.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Design/Updating/Updater.h>
#include <Curve/Curve.h>
#include <Curve/Mesh/Vertex.h>
#include <JuceHeader.h>

#include "../Initializer.h"
#include "../FileManager.h"
#include <Inter/Interactor.h>
#include "../../Audio/Effects/Unison.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Util/CycleEnums.h"
#include "../../UI/Effects/EffectGuiRegistry.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Effects/WaveshaperUI.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/ModMatrixPanel.h"
#include "../../UI/Panels/OscControlPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"

using namespace juce;
using Catch::Approx;

namespace {
    void seedDefaultMeshLibrary(SingletonRepo& repo) {
        auto& meshLib = repo.get<MeshLibrary>("MeshLibrary");

        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);

        meshLib.addLayer(LayerGroups::GroupVolume);
        meshLib.addLayer(LayerGroups::GroupPitch);
        meshLib.addLayer(LayerGroups::GroupScratch);
        meshLib.addLayer(LayerGroups::GroupGuideCurve);
        meshLib.addLayer(LayerGroups::GroupTime);
        meshLib.addLayer(LayerGroups::GroupSpect);
        meshLib.addLayer(LayerGroups::GroupPhase);
        meshLib.addLayer(LayerGroups::GroupWavePitch);
        meshLib.addLayer(LayerGroups::GroupWaveshaper);
        meshLib.addLayer(LayerGroups::GroupIrModeller);

        Mesh* waveshaperMesh = meshLib.getCurrentMesh(LayerGroups::GroupWaveshaper);
        Mesh* irModellerMesh = meshLib.getCurrentMesh(LayerGroups::GroupIrModeller);

        repo.get<WaveshaperUI>("WaveshaperUI").getEffectRasterizer()->setMesh(waveshaperMesh);
        repo.get<IrModellerUI>("IrModellerUI").getEffectRasterizer()->setMesh(irModellerMesh);
        repo.get<IrModeller>("IrModeller").setMesh(irModellerMesh);
    }

    class ScopedPresetLoadSuppression {
    public:
        explicit ScopedPresetLoadSuppression(SingletonRepo& repo) :
                updater                     (repo.get<Updater>("Updater"))
            ,   ignoringEditMessages        (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::IgnoringEditMessages), true)
            ,   ignoringMessages            (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::IgnoringMessages), true) {
            updater.clearPendingUpdates();
        }

        ~ScopedPresetLoadSuppression() {
            updater.clearPendingUpdates();
        }

    private:
        Updater& updater;
        ScopedValueSetter<int> ignoringEditMessages;
        ScopedValueSetter<int> ignoringMessages;
    };

    class CycleTestHarness {
    public:
        CycleTestHarness() {
            if (juceInitRefCount++ == 0) {
                juceInitialiser = std::make_unique<ScopedJuceInitialiser_GUI>();
            }

            if (refCount++ == 0) {
                Curve::calcTable();
            }

            initializer = std::make_unique<Initializer>();
            repo = initializer->getSingletonRepo();

            repo->setSuppressAudioDeviceInit(true);
            repo->setSuppressSavableAutoRegistration(true);
            repo->setSuppressInitializerInit(true);
            repo->instantiate();
            initializer->setConstants();
            initializer->setDefaultSettings();
            initializer->instantiate();
            repo->setMorphPositioner(&repo->get<MorphPanel>("MorphPanel"));
            seedDefaultMeshLibrary(*repo);
            repo->init();
            initializer->doPostInitWiring();

            auto& document = repo->get<Document>("Document");
            document.registerSavable(&repo->get<MeshLibrary>("MeshLibrary"));
            document.registerSavable(&repo->get<OscControlPanel>("OscControlPanel"));
            document.registerSavable(&repo->get<Settings>("Settings"));
            document.registerSavable(&repo->get<MainPanel>("MainPanel"));
            document.registerSavable(&repo->get<ModMatrixPanel>("ModMatrixPanel"));
            document.registerSavable(&repo->get<GuideCurvePanel>("GuideCurvePanel"));
            document.registerSavable(&repo->get<MorphPanel>("MorphPanel"));
            document.registerSavable(&repo->get<Envelope2D>("Envelope2D"));
        }

        ~CycleTestHarness() {
            if (initializer != nullptr) {
                initializer->freeUIResources();
            }

            initializer = nullptr;

            if (--refCount == 0) {
                Curve::deleteTable();
            }

            if (--juceInitRefCount == 0) {
                juceInitialiser = nullptr;
            }
        }

        SingletonRepo& getRepo() const {
            return *repo;
        }

    private:
        inline static int refCount = 0;
        inline static int juceInitRefCount = 0;
        inline static std::unique_ptr<ScopedJuceInitialiser_GUI> juceInitialiser;

        std::unique_ptr<Initializer> initializer;
        SingletonRepo* repo{};
    };

    bool isLegacyXmlPreset(const File& presetFile) {
        std::unique_ptr<InputStream> stream(presetFile.createInputStream());
        DocumentDetails details;

        if (stream == nullptr || !Document::readHeader(stream.get(), details, 0xc0dedbad)) {
            return false;
        }

        stream->setPosition(Document::headerSizeBytes);
        GZIPDecompressorInputStream decompressor(stream.get(), false);
        String payload = decompressor.readEntireStreamAsString().trimStart();
        return payload.startsWithChar('<');
    }

    String normalisedPresetJson(Document& document) {
      #ifdef JUCE_DEBUG
        var parsed = JSON::parse(document.getPresetString());
        REQUIRE_FALSE(parsed.isVoid());

        auto* root = parsed.getDynamicObject();
        REQUIRE(root != nullptr);

        var preset = root->getProperty("preset");
        auto* presetObject = preset.getDynamicObject();
        REQUIRE(presetObject != nullptr);

        var details = presetObject->getProperty("details");
        auto* detailsObject = details.getDynamicObject();
        REQUIRE(detailsObject != nullptr);

        detailsObject->setProperty("modifiedMillis", 0);
        presetObject->removeProperty("modMatrix");

        return JSON::toString(parsed, true);
      #else
        ignoreUnused(document);
        FAIL("Round-trip test requires JUCE_DEBUG getPresetString()");
      #endif
    }

    bool hasMapping(const Array<ModMatrixPanel::Mapping>& mappings, int inputId, int outputId, int dim) {
        for (const auto& mapping : mappings) {
            if (mapping.in == inputId && mapping.out == outputId && mapping.dim == dim) {
                return true;
            }
        }

        return false;
    }
}

TEST_CASE("Cycle opens its canonical shipped default preset",
        "[cycle][preset][default]") {
    CycleTestHarness harness;
    auto& fileManager = harness.getRepo().get<FileManager>("FileManager");

    fileManager.openDefaultPreset();

    REQUIRE(File(fileManager.getCurrentPresetName()).getFileName() == "OohAah.cyc");
}

TEST_CASE("Legacy presets round trip through Document into stable current JSON", "[cycle][preset][roundtrip]") {
    File presetDir(String(CYCLE_SOURCE_DIR) + "/content/presets");
    Array<File> legacyPresets;

    REQUIRE(presetDir.isDirectory());
    presetDir.findChildFiles(legacyPresets, File::findFiles, false, "*.cyc");
    legacyPresets.sort();

    int exercisedPresetCount = 0;

    for (const auto& presetFile : legacyPresets) {
        if (!isLegacyXmlPreset(presetFile)) {
            continue;
        }

        DYNAMIC_SECTION("Round trip " << presetFile.getFileName().toStdString()) {
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            auto& document = repo.get<Document>("Document");
            std::string firstSnapshot;

            {
                ScopedPresetLoadSuppression suppressPresetUpdates(repo);
                REQUIRE(document.open(presetFile.getFullPathName()));
                document.getDetails().setFilename(presetFile.getFullPathName());
                firstSnapshot = normalisedPresetJson(document).toStdString();
            }

            MemoryOutputStream savedPreset;
            document.save(&savedPreset);
            REQUIRE(savedPreset.getDataSize() > Document::headerSizeBytes);

            MemoryInputStream savedInput(savedPreset.getData(), savedPreset.getDataSize(), false);

            std::string secondSnapshot;
            {
                ScopedPresetLoadSuppression suppressPresetUpdates(repo);
                REQUIRE(document.open(&savedInput));
                secondSnapshot = normalisedPresetJson(document).toStdString();
            }

            const bool snapshotsMatch = secondSnapshot == firstSnapshot;
            REQUIRE(snapshotsMatch);

            ++exercisedPresetCount;
        }

        break;
    }

    REQUIRE(exercisedPresetCount > 0);
}

TEST_CASE("Legacy presets can migrate to canonical JSON without live document application",
          "[cycle][preset][migration]") {
    File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/old/calming-keys.cyc");

    REQUIRE(presetFile.existsAsFile());

    var migrated = Document::readPresetJSON(presetFile.getFullPathName(), 0xc0dedbad);
    auto* root = migrated.getDynamicObject();

    REQUIRE(root != nullptr);
    REQUIRE(root->getProperty("format").toString() == "amaranth-preset");
    REQUIRE(int(root->getProperty("schemaVersion")) == 2);
    REQUIRE(PresetJson::getObject(root->getProperty("preset")) != nullptr);
}

TEST_CASE("Cycle 1.8 presets restore split envelopes and authored master volume",
          "[cycle][preset][migration]") {
    File multilayerPreset(String(CYCLE_SOURCE_DIR) + "/content/presets/Epiano2.cyc");
    REQUIRE(multilayerPreset.existsAsFile());

    var migrated = Document::readPresetJSON(multilayerPreset.getFullPathName(), 0xc0dedbad);
    var preset = PresetJson::property(migrated, "preset");
    var meshLibraryJson = PresetJson::property(preset, "meshLibrary");
    const auto* meshGroups = PresetJson::getArray(PresetJson::property(meshLibraryJson, "groups"));
    REQUIRE(meshGroups != nullptr);
    REQUIRE(isPositiveAndBelow(LayerGroups::GroupScratch, meshGroups->size()));

    const auto* scratchMeshLayers = PresetJson::getArray(
            PresetJson::property(meshGroups->getReference(LayerGroups::GroupScratch), "layers"));
    REQUIRE(scratchMeshLayers != nullptr);
    REQUIRE(scratchMeshLayers->size() == 4);

    var envelopeProps = PresetJson::property(preset, "envelopeProps");
    var envelopeGroups = PresetJson::property(envelopeProps, "groups");
    var scratchEnvelopeGroup = PresetJson::property(envelopeGroups, "scratch");
    const auto* scratchEnvelopeLayers = PresetJson::getArray(
            PresetJson::property(scratchEnvelopeGroup, "layers"));
    REQUIRE(scratchEnvelopeLayers != nullptr);
    REQUIRE(scratchEnvelopeLayers->size() == 4);

    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& document = repo.get<Document>("Document");
    auto& meshLibrary = repo.get<MeshLibrary>("MeshLibrary");
    auto& oscControls = repo.get<OscControlPanel>("OscControlPanel");
    File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/CalmingKeys.cyc");

    REQUIRE(presetFile.existsAsFile());

    {
        ScopedPresetLoadSuppression suppressPresetUpdates(repo);
        REQUIRE(document.open(presetFile.getFullPathName()));
    }

    const auto& volumeGroup = meshLibrary.getLayerGroup(LayerGroups::GroupVolume);
    const auto& scratchGroup = meshLibrary.getLayerGroup(LayerGroups::GroupScratch);
    const auto& wavePitchGroup = meshLibrary.getLayerGroup(LayerGroups::GroupWavePitch);
    const auto& guideGroup = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    const auto& irModelGroup = meshLibrary.getLayerGroup(LayerGroups::GroupIrModeller);

    REQUIRE(volumeGroup.size() == 1);
    REQUIRE(volumeGroup.layers[0].mesh->getNumVerts() > 0);
    REQUIRE(volumeGroup.layers[0].props->active);
    REQUIRE(scratchGroup.size() == 1);
    REQUIRE(scratchGroup.layers[0].mesh->getNumVerts() > 0);
    REQUIRE(wavePitchGroup.size() == 1);
    REQUIRE(guideGroup.size() == 1);
    REQUIRE(guideGroup.layers[0].mesh->getNumVerts() == 6);
    REQUIRE(guideGroup.layers[0].mesh->getVerts()[0]->values[Vertex::Time] == Approx(0.0));
    REQUIRE(guideGroup.layers[0].mesh->getVerts()[0]->values[Vertex::Phase]
            == Approx(0.047311931848526));
    REQUIRE(guideGroup.layers[0].mesh->getVerts()[0]->values[Vertex::Amp]
            == Approx(0.458333313465118));
    REQUIRE(irModelGroup.size() == 1);
    REQUIRE(irModelGroup.layers[0].mesh->getNumVerts() == 12);
    REQUIRE(irModelGroup.layers[0].mesh->getVerts()[3]->values[Vertex::Phase]
            == Approx(0.067500002682209));
    REQUIRE(irModelGroup.layers[0].mesh->getVerts()[3]->values[Vertex::Amp] == Approx(1.0));
    REQUIRE(oscControls.getVolumeScale()
            == Approx(OscControlPanel::scaleVolume(0.35384615384615381f)));
}

TEST_CASE("Post-load lifecycle reset preserves individual Unison voices",
          "[cycle][preset][unison]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& document = repo.get<Document>("Document");
    auto& effects = repo.get<EffectGuiRegistry>("EffectGuiRegistry");
    auto& unison = repo.get<Unison>("Unison");
    File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/Blinding.cyc");

    document.registerSavable(&effects);
    REQUIRE(presetFile.existsAsFile());

    {
        ScopedPresetLoadSuppression suppressPresetUpdates(repo);
        REQUIRE(document.open(presetFile.getFullPathName()));
    }

    REQUIRE(unison.getGraphicParams().voices.size() == 10);
    repo.resetSingletons();
    REQUIRE(unison.getGraphicParams().voices.size() == 10);

    unison.audioThreadUpdate();
    REQUIRE(unison.getOrder(true) == 10);
    REQUIRE(unison.isStereo());
}

TEST_CASE("Cello Visual DSP phase rendering follows its red axis and guide curve",
          "[cycle][preset][rasterization][guide-curves]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& document = repo.get<Document>("Document");
    auto& meshLibrary = repo.get<MeshLibrary>("MeshLibrary");
    auto& guidePanel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& rasterizer = repo.get<PhaseRasterizer>("PhaseRasterizer");
    auto& settings = repo.get<Settings>("Settings");
    File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");

    REQUIRE(presetFile.existsAsFile());

    {
        ScopedPresetLoadSuppression suppressPresetUpdates(repo);
        REQUIRE(document.open(presetFile.getFullPathName()));
    }

    Mesh* phaseMesh = meshLibrary.getCurrentMesh(LayerGroups::GroupPhase);
    REQUIRE(phaseMesh != nullptr);
    REQUIRE(phaseMesh->hasEnoughCubesForCrossSection());
    REQUIRE(phaseMesh->getCubes()[0]->guideCurveAt(Vertex::Red) >= 0);

    guidePanel.rasterizeAllTables();
    settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = Vertex::Red;

    MorphPosition lowRed;
    lowRed.time.setValueDirect(0.5f);
    lowRed.red.setValueDirect(0.25f);
    lowRed.blue.setValueDirect(0.5f);
    rasterizer.setMorphPosition(lowRed);
    rasterizer.renderWaveformOnly(phaseMesh);
    std::vector<Intercept> lowRedIntercepts = rasterizer.result().intercepts;

    MorphPosition highRed = lowRed;
    highRed.red.setValueDirect(0.75f);
    rasterizer.setMorphPosition(highRed);
    rasterizer.renderWaveformOnly(phaseMesh);
    std::vector<Intercept> highRedIntercepts = rasterizer.result().intercepts;

    REQUIRE_FALSE(lowRedIntercepts.empty());
    REQUIRE(highRedIntercepts.size() == lowRedIntercepts.size());

    bool surfaceChanged = false;
    for (size_t index = 0; index < lowRedIntercepts.size(); ++index) {
        const Intercept& low = lowRedIntercepts[index];
        const Intercept& high = highRedIntercepts[index];
        surfaceChanged |= std::abs(low.x - high.x) > 0.0001f;
        surfaceChanged |= std::abs(low.y - high.y) > 0.0001f;
        surfaceChanged |= std::abs(low.adjustedX - high.adjustedX) > 0.0001f;
    }

    REQUIRE(surfaceChanged);

    rasterizer.setGuideCurveProvider(nullptr);
    rasterizer.renderWaveformOnly(phaseMesh);
    const std::vector<Intercept>& unguidedIntercepts = rasterizer.result().intercepts;
    REQUIRE(unguidedIntercepts.size() == highRedIntercepts.size());

    bool guideChangedSurface = false;
    for (size_t index = 0; index < highRedIntercepts.size(); ++index) {
        guideChangedSurface |= std::abs(
                highRedIntercepts[index].adjustedX
                - unguidedIntercepts[index].adjustedX) > 0.0001f;
    }

    REQUIRE(guideChangedSurface);
    rasterizer.setGuideCurveProvider(&guidePanel);
}

TEST_CASE("Legacy pierce preset restores modulation matrix wiring", "[cycle][preset][mod-matrix]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& document = repo.get<Document>("Document");
    auto& modMatrix = repo.get<ModMatrixPanel>("ModMatrixPanel");
    File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/old/pierce.cyc");

    REQUIRE(presetFile.existsAsFile());

    {
        ScopedPresetLoadSuppression suppressPresetUpdates(repo);
        REQUIRE(document.open(presetFile.getFullPathName()));
    }

    REQUIRE_FALSE(modMatrix.mappings.isEmpty());
    REQUIRE(hasMapping(modMatrix.mappings, ModMatrixPanel::VoiceTime, ModMatrixPanel::TimeSurfId, ModMatrixPanel::YellowDim));
    REQUIRE(hasMapping(modMatrix.mappings, ModMatrixPanel::KeyScale, ModMatrixPanel::TimeSurfId, ModMatrixPanel::RedDim));
    REQUIRE(hasMapping(modMatrix.mappings, ModMatrixPanel::ModWheel, ModMatrixPanel::TimeSurfId, ModMatrixPanel::BlueDim));
}

TEST_CASE("Modulation matrix JSON preserves Utility values", "[cycle][preset][mod-matrix]") {
    CycleTestHarness harness;
    auto& modMatrix = harness.getRepo().get<ModMatrixPanel>("ModMatrixPanel");
    modMatrix.initializeDefaults();
    modMatrix.getParamGroup().setKnobValue(0, 0.23f, false);
    modMatrix.getParamGroup().setKnobValue(19, 0.87f, false);

    var encoded = modMatrix.writeJSON();
    modMatrix.getParamGroup().setKnobValue(0, 0.0f, false);
    modMatrix.getParamGroup().setKnobValue(19, 0.0f, false);

    REQUIRE(modMatrix.readJSON(encoded));
    REQUIRE(modMatrix.getUtilityValue(0) == Approx(0.23f));
    REQUIRE(modMatrix.getUtilityValue(19) == Approx(0.87f));

    encoded.getDynamicObject()->removeProperty("utilities");
    REQUIRE(modMatrix.readJSON(encoded));
    REQUIRE(modMatrix.getUtilityValue(0) == Approx(0.0f));
    REQUIRE(modMatrix.getUtilityValue(19) == Approx(0.0f));
}

TEST_CASE("Guide curve noise contribution is bipolar", "[cycle][guide-curves]") {
    CycleTestHarness harness;
    auto& guidePanel = harness.getRepo().get<GuideCurvePanel>("GuideCurvePanel");

    auto root = PresetJson::object();
    Array<var> guides;
    auto guide = PresetJson::object();
    guide->setProperty("noiseLevel", 1.0);
    guide->setProperty("offsetLevel", 0.0);
    guide->setProperty("phaseLevel", 0.0);
    guide->setProperty("noiseSeed", 0);
    guides.add(PresetJson::toVar(guide));
    root->setProperty("guides", var(guides));

    REQUIRE(guidePanel.readJSON(PresetJson::toVar(root)));

    constexpr float progress = 0.25f;
    const int tableIndex = int(progress * (GuideCurvePanel::tableSize - 1));
    Buffer<Float32> table = guidePanel.getTable(0);
    REQUIRE_FALSE(table.empty());
    REQUIRE(isPositiveAndBelow(tableIndex, table.size()));

    const float baseValue = table[tableIndex];
    float minimumDelta = 1.f;
    float maximumDelta = -1.f;

    for (int seed = 0; seed < 1024; ++seed) {
        GuideCurveProvider::NoiseContext context;
        context.noiseSeed = seed;

        float delta = guidePanel.getTableValue(0, progress, context) - baseValue;
        minimumDelta = jmin(minimumDelta, delta);
        maximumDelta = jmax(maximumDelta, delta);
    }

    REQUIRE(minimumDelta < -0.01f);
    REQUIRE(maximumDelta > 0.01f);
}

TEST_CASE("Guide waveform edits replace prepared samples before the next read", "[cycle][guide-curves]") {
    CycleTestHarness harness;
    auto& panel = harness.getRepo().get<GuideCurvePanel>("GuideCurvePanel");
    auto* mesh = panel.getCurrentMesh();
    REQUIRE(mesh != nullptr);
    mesh->destroy();
    for (float phase : { 0.f, 0.25f, 0.75f, 1.f }) {
        mesh->addVertex(new Vertex(phase, 0.25f));
    }
    panel.rasterizeAllTables();

    const auto read = [&panel]() {
        std::array<float, 512> actual {};
        std::array<float, 512> expected {};
        Buffer<float> reference(expected.data(), (int) expected.size());
        reference.downsampleFrom(panel.getTable(0));
        reference.mul(0.75f);
        panel.sampleScaled(0, { actual.data(), (int) actual.size() }, {}, 0.75f);
        CHECK(actual == expected);
        return actual;
    };
    const auto before = read();
    for (auto* vertex : mesh->getVerts()) {
        vertex->values[Vertex::Amp] = 0.75f;
    }
    panel.rasterizeTable();
    CHECK(read() != before);
}
