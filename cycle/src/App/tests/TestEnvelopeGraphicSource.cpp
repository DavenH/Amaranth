#include <algorithm>
#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/PresetPreparationCostProof.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleEnvelopeDefaults.h"
#include "../CycleLayerGroups.h"
#include "../CycleMeshDocument.h"
#include "../EnvelopeGraphicSource.h"
#include "../MeshPresetCatalog.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Util/CycleEnums.h"

namespace {
    using Status = EnvelopeGraphicSource::Status;
    using Publication = EnvelopeGraphicSource::Publication;

    constexpr std::array<int, 4> groups { LayerGroups::GroupVolume, LayerGroups::GroupPitch,
                                        LayerGroups::GroupScratch, LayerGroups::GroupWavePitch };
    constexpr EnvelopeGraphicSource::Duration duration { 2.5f, 7 };

    struct Updates : Updateable::Listener {
        void preUpdateHook(int type) override {
            REQUIRE(type == Update);
            ++count;
        }
        int count {};
    };

    struct CountingGuideProvider final : GuideCurveProvider {
        explicit CountingGuideProvider(SingletonRepo& repository) :
                repository (repository)
            ,   original   (repository.getGuideCurveProviderPtr()) {
            REQUIRE(original != nullptr);
            repository.setGuideCurveProvider(this);
        }

        ~CountingGuideProvider() {
            repository.setGuideCurveProvider(original);
        }

        CountingGuideProvider(const CountingGuideProvider&) = delete;
        CountingGuideProvider& operator=(const CountingGuideProvider&) = delete;

        void beginAccess() override {
            ++begins;
            original->beginAccess();
        }

        void endAccess() override {
            ++ends;
            original->endAccess();
        }

        float getTableValue(int index, float progress, const NoiseContext& context) override {
            ++reads;
            return original->getTableValue(index, progress, context);
        }

        void sampleDownAddNoise(int index, Buffer<float> destination, const NoiseContext& context) override {
            ++reads;
            original->sampleDownAddNoise(index, destination, context);
        }

        Buffer<Float32> getTable(int index) override {
            ++reads;
            return original->getTable(index);
        }

        int getTableDensity(int index) override {
            ++reads;
            return original->getTableDensity(index);
        }

        int begins {};
        int ends {};
        int reads {};
        SingletonRepo& repository;
        GuideCurveProvider* original;
    };

    struct Fixture {
        Fixture() : source(engine.repository()) {
            engine.initialiseCold(1);
            for (size_t index = 0; index < groups.size(); ++index) {
                rasterizer(groups[index]).addListener(&updates[index]);
            }
        }

        SingletonRepo& repo() { return engine.repository(); }
        MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
        int& currentGroup() { return repo().get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentEnvGroup); }

        Rasterization::Rasterizer& rasterizer(int group) {
            if (auto* envelope = source.envelopeRasterizer(group)) {
                return *envelope;
            }
            REQUIRE(group == LayerGroups::GroupWavePitch);
            return repo().get<FXRasterizer>("EnvWavePitchRast");
        }

        void requireUpdates(int selected, int count) {
            for (size_t index = 0; index < groups.size(); ++index) {
                CAPTURE(groups[index]);
                REQUIRE(updates[index].count == (groups[index] == selected ? count : 0));
            }
        }

        void resetUpdates() {
            for (auto& observation : updates) {
                observation.count = 0;
            }
        }

        void initialiseLayer(int group) {
            if (group == LayerGroups::GroupWavePitch) {
                auto* mesh = library().getCurrentMesh(group);
                REQUIRE(mesh != nullptr);
                if (mesh->getNumVerts() == 0) {
                    mesh->addVertex(new Vertex(0.f, 0.35f));
                    mesh->addVertex(new Vertex(0.45f, 0.8f));
                    mesh->addVertex(new Vertex(1.f, 0.5f));
                }
                return;
            }
            auto kind = CycleEnvelopeDefaults::Kind::Volume;
            if (group == LayerGroups::GroupPitch) {
                kind = CycleEnvelopeDefaults::Kind::Pitch;
            } else if (group == LayerGroups::GroupScratch) {
                kind = CycleEnvelopeDefaults::Kind::Scratch;
            }
            CycleEnvelopeDefaults::initialiseIfNeeded(library().getCurrentEnvMesh(group),
                    kind, repo().getMorphPosition(), 0.001f);
        }

        void openAuthoredPreset() {
            const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/31BMI.cyc");
            REQUIRE(file.existsAsFile());
            REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
            engine.guideRuntime().prepareAllTables();
            resetUpdates();
        }

        ColdBootstrapProof::PrivateHome home;
        // Real effect codecs can schedule timers; retain JUCE through engine teardown.
        juce::ScopedJuceInitialiser_GUI events;
        std::array<Updates, 4> updates;
        CycleEngineBootstrap engine;
        EnvelopeGraphicSource source;
    };

    void requireSameSnapshot(const Rasterization::SnapshotView& actual, const Rasterization::SnapshotView& expected) {
        REQUIRE(actual.isSampleable());
        REQUIRE(expected.isSampleable());
        REQUIRE(actual.waveX().size() == expected.waveX().size());
        REQUIRE(actual.waveY().size() == expected.waveY().size());
        REQUIRE(actual.waveX().normDiffL2(expected.waveX()) < 1.0e-7f);
        REQUIRE(actual.waveY().normDiffL2(expected.waveY()) < 1.0e-7f);
        REQUIRE(actual.zeroIndex() == expected.zeroIndex());
        REQUIRE(actual.oneIndex() == expected.oneIndex());
        REQUIRE(actual.paddingSize() == expected.paddingSize());
        REQUIRE(actual.colorPoints().size() == expected.colorPoints().size());
        REQUIRE(actual.intercepts().size() == expected.intercepts().size());
        for (size_t index = 0; index < actual.intercepts().size(); ++index) {
            REQUIRE(actual.intercepts()[index].x == expected.intercepts()[index].x);
            REQUIRE(actual.intercepts()[index].y == expected.intercepts()[index].y);
        }
    }

    void prepareLegacyEnvelope(EnvRasterizer& legacy, Mesh* mesh, MorphPosition position) {
        legacy.setMesh(mesh);
        legacy.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        position.updateToTarget();
        position.resetTime();
        legacy.setMorphPosition(position);
        legacy.setWantOneSamplePerCycle(false);
        legacy.performUpdate(Update);
    }

    void requireLegacyEnvelope(const Publication& actual, EnvRasterizer& legacy) {
        const auto expected = legacy.snapshotView();
        requireSameSnapshot(actual.snapshot, expected);

        int loopIndex, sustainIndex;
        legacy.getIndices(loopIndex, sustainIndex);
        const auto& intercepts = expected.intercepts();
        const float loop = juce::isPositiveAndBelow(loopIndex, static_cast<int>(intercepts.size()))
                ? intercepts[loopIndex].x : -1.f;
        const float sustain = juce::isPositiveAndBelow(sustainIndex, static_cast<int>(intercepts.size()))
                ? intercepts[sustainIndex].x : -1.f;
        REQUIRE(actual.loopStart == loop);
        REQUIRE(actual.sustain == sustain);
        REQUIRE(actual.end == intercepts.back().x);
    }

    void requireNoOwnedCopiesOrSerialization(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }
}

TEST_CASE("Startup envelope configuration restores dimensions without binding the changed current mesh or preparing",
          "[cycle][envelope-graphic-source][legacy-boundary][startup]") {
    for (int group : groups) {
        DYNAMIC_SECTION("configured group=" << group) {
            Fixture fixture;
            fixture.currentGroup() = group;
            fixture.initialiseLayer(group);
            fixture.engine.guideRuntime().prepareAllTables();
            const auto original = fixture.source.prepareCrossSection(MorphPosition(0.f, 0.3f, 0.4f), duration);
            REQUIRE(original.status == Status::Ready);
            auto* oldMesh = fixture.library().getCurrentMesh(group);
            REQUIRE(oldMesh != nullptr);
            REQUIRE(fixture.library().addLayer(group));
            fixture.library().setCurrentIndex(group, 1);
            fixture.initialiseLayer(group);
            auto* replacement = fixture.library().getCurrentMesh(group);
            REQUIRE(replacement != nullptr);
            REQUIRE(replacement != oldMesh);
            for (auto* vertex : replacement->getVerts()) {
                vertex->values[Vertex::Amp] = 0.1f;
            }

            const Dimensions wrongDims(Vertex::Amp, Vertex::Phase, Vertex::Time, Vertex::Blue);
            if (auto* envelope = fixture.source.envelopeRasterizer(group)) {
                envelope->setDims(wrongDims);
            } else {
                fixture.repo().get<FXRasterizer>("EnvWavePitchRast").setDims(wrongDims);
            }
            fixture.resetUpdates();
            const auto fills = fixture.engine.guideRuntime().preparationCount();
            const auto bakes = fixture.engine.guideRuntime().waveformPreparationCount();
            {
                CountingGuideProvider provider(fixture.repo());
                const auto before = MeshOperationDiagnostics::counts();
                REQUIRE(fixture.source.configureCurrent() == &fixture.rasterizer(group));
                const auto retained = fixture.rasterizer(group).snapshotView();
                REQUIRE(&retained.intercepts() == &original.snapshot.intercepts());
                REQUIRE(retained.waveY().get() == original.snapshot.waveY().get());
                if (auto* envelope = fixture.source.envelopeRasterizer(group)) {
                    REQUIRE(envelope->getCurrentMesh() == oldMesh);
                }
                REQUIRE(fixture.currentGroup() == group);
                REQUIRE(fixture.library().getCurrentIndex(group) == 1);
                REQUIRE(provider.begins == 0);
                REQUIRE(provider.ends == 0);
                REQUIRE(provider.reads == 0);
                fixture.requireUpdates(-1, 0);
                requireNoOwnedCopiesOrSerialization(before);
                REQUIRE(fixture.engine.guideRuntime().preparationCount() == fills);
                REQUIRE(fixture.engine.guideRuntime().waveformPreparationCount() == bakes);
            }

            // An explicit later update must use restored dimensions and the old binding.
            fixture.rasterizer(group).performUpdate(Update);
            requireSameSnapshot(fixture.rasterizer(group).snapshotView(), original.snapshot);
        }
    }
}

TEST_CASE("First envelope binding honors restored group and current layer without materialization",
          "[cycle][envelope-graphic-source][restoration]") {
    for (int group : groups) {
        DYNAMIC_SECTION("restored group=" << group) {
            Fixture fixture;
            auto& library = fixture.library();
            REQUIRE(library.addLayer(group));
            library.setCurrentIndex(group, 1);
            fixture.initialiseLayer(group);
            fixture.currentGroup() = group;
            auto& document = fixture.repo().get<CycleMeshDocument>("CycleMeshDocument");
            const auto saved = document.writeJSON();
            fixture.currentGroup() = LayerGroups::GroupVolume;
            library.setCurrentIndex(group, 0);
            REQUIRE(document.readJSON(saved));
            REQUIRE(fixture.currentGroup() == group);
            REQUIRE(library.getCurrentIndex(group) == 1);
            fixture.resetUpdates();

            EnvelopeGraphicSource firstBinding(fixture.repo());
            REQUIRE(firstBinding.bindCurrent() == &fixture.rasterizer(group));
            if (auto* envelope = firstBinding.envelopeRasterizer(group)) {
                REQUIRE(envelope->getCurrentMesh() == library.getCurrentEnvMesh(group));
            }
            const auto captured = firstBinding.snapshotCurrent(duration);
            REQUIRE(captured.group == group);
            REQUIRE(captured.layer == 1);
            REQUIRE_FALSE(captured.snapshot.isSampleable());
            firstBinding.rebindCurrentMeshes();
            REQUIRE(fixture.currentGroup() == group);
            REQUIRE(library.getCurrentIndex(group) == 1);
            fixture.requireUpdates(-1, 0);
        }
    }
}

TEST_CASE("Legacy envelope rebind changes only the three original mesh bindings without preparation",
          "[cycle][envelope-graphic-source][legacy-boundary]") {
    Fixture fixture;
    fixture.currentGroup() = LayerGroups::GroupWavePitch;
    fixture.initialiseLayer(LayerGroups::GroupWavePitch);
    auto& wavePitch = fixture.rasterizer(LayerGroups::GroupWavePitch);
    REQUIRE(fixture.source.bindCurrent() == &wavePitch);
    wavePitch.performUpdate(Update);
    const auto originalWave = wavePitch.snapshotView();
    REQUIRE(originalWave.isSampleable());
    std::array<Rasterization::SnapshotView, 4> originalSnapshots;

    for (size_t index = 0; index < groups.size(); ++index) {
        originalSnapshots[index] = fixture.rasterizer(groups[index]).snapshotView();
        REQUIRE(fixture.library().addLayer(groups[index]));
        fixture.library().setCurrentIndex(groups[index], 1);
        fixture.initialiseLayer(groups[index]);
    }
    auto* replacement = fixture.library().getCurrentMesh(LayerGroups::GroupWavePitch);
    for (auto* vertex : replacement->getVerts()) {
        vertex->values[Vertex::Amp] = 0.1f;
    }
    fixture.source.rebindCurrentMeshes();
    fixture.requireUpdates(-1, 0);
    REQUIRE(fixture.currentGroup() == LayerGroups::GroupWavePitch);
    for (size_t index = 0; index < groups.size(); ++index) {
        const auto captured = fixture.rasterizer(groups[index]).snapshotView();
        REQUIRE(&captured.intercepts() == &originalSnapshots[index].intercepts());
        if (auto* envelope = fixture.source.envelopeRasterizer(groups[index])) {
            REQUIRE(envelope->getCurrentMesh() == fixture.library().getCurrentEnvMesh(groups[index]));
        }
    }
    wavePitch.performUpdate(Update);
    requireSameSnapshot(wavePitch.snapshotView(), originalWave);
}

TEST_CASE("Legacy WavePitch layer binding uses the typed current mesh instead of the effective preview",
          "[cycle][envelope-graphic-source][legacy-boundary][preview]") {
    Mesh preview;
    preview.addVertex(new Vertex(0.f, 0.15f));
    preview.addVertex(new Vertex(0.6f, 0.2f));
    preview.addVertex(new Vertex(1.f, 0.1f));
    Fixture fixture;
    constexpr int group = LayerGroups::GroupWavePitch;
    fixture.currentGroup() = group;
    fixture.initialiseLayer(group);
    auto& library = fixture.library();
    auto& rasterizer = fixture.repo().get<FXRasterizer>("EnvWavePitchRast");
    library.beginPreviewMesh(group, &preview);
    REQUIRE(library.getEffectiveMesh(group) == &preview);
    REQUIRE(library.getCurrentMesh(group) != &preview);
    REQUIRE(fixture.source.bindCurrent() == &rasterizer);
    rasterizer.performUpdate(Update);
    const auto preparedPreview = rasterizer.snapshotView();
    REQUIRE(preparedPreview.isSampleable());
    REQUIRE(preparedPreview.intercepts().front().y == 0.15f);
    library.endPreviewMesh(group);

    // Original switching leaves the previous WavePitch binding intact if no effective mesh exists.
    auto& layer = library.getCurrentLayer(group);
    auto* currentMesh = layer.mesh;
    layer.mesh = nullptr;
    auto* rebound = fixture.source.bindCurrent();
    layer.mesh = currentMesh;
    REQUIRE(rebound == &rasterizer);
    rasterizer.performUpdate(Update);
    requireSameSnapshot(rasterizer.snapshotView(), preparedPreview);

    library.beginPreviewMesh(group, &preview);
    REQUIRE(library.getCurrentMesh(group) != nullptr);
    REQUIRE(library.getCurrentEnvMesh(group) == nullptr);
    const auto before = rasterizer.snapshotView();
    fixture.source.rebindCurrentLayerMesh();
    fixture.requireUpdates(-1, 0);
    REQUIRE(library.getEffectiveMesh(group) == &preview);
    const auto reboundSnapshot = rasterizer.snapshotView();
    REQUIRE(&reboundSnapshot.intercepts() == &before.intercepts());
    REQUIRE_FALSE(rasterizer.canRasterizeWaveform());
    rasterizer.performUpdate(Update);
    const auto cleared = rasterizer.snapshotView();
    REQUIRE_FALSE(cleared.isSampleable());
    REQUIRE(cleared.waveY().empty());
    library.endPreviewMesh(group);
}

TEST_CASE("Native cross sections preserve inherited graphical flags and playback mode",
          "[cycle][envelope-graphic-source][legacy-state]") {
    Fixture fixture;
    fixture.currentGroup() = LayerGroups::GroupVolume;
    auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
    REQUIRE(mesh != nullptr);
    REQUIRE_FALSE(mesh->getCubes().empty());
    mesh->loopCubes.insert(mesh->getCubes().front());
    auto* graphic = fixture.source.envelopeRasterizer(LayerGroups::GroupVolume);
    REQUIRE(graphic != nullptr);
    graphic->setLowresCurves(true);
    graphic->setCalcDepthDimensions(true);
    graphic->setToOverrideDim(true);
    graphic->setWantOneSamplePerCycle(true);
    graphic->setMode(EnvRasterizer::Looping);
    EnvRasterizer legacy(*graphic);
    const MorphPosition position(0.8f, 0.3f, 0.4f);
    prepareLegacyEnvelope(legacy, mesh, position);

    const auto actual = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(actual.status == Status::Ready);
    REQUIRE(graphic->getMode() == EnvRasterizer::Looping);
    REQUIRE_FALSE(graphic->wantsOneSamplePerCycle());
    requireLegacyEnvelope(actual, legacy);
    fixture.requireUpdates(LayerGroups::GroupVolume, 1);
}

TEST_CASE("Envelope chooser bindings preserve original graphical preparation and owning effective reads",
          "[cycle][envelope-graphic-source][chooser-preview]") {
    Fixture fixture;
    fixture.openAuthoredPreset();
    constexpr int group = LayerGroups::GroupVolume;
    fixture.currentGroup() = group;
    auto& library = fixture.library();
    auto* durable = library.getCurrentEnvMesh(group);
    REQUIRE(durable != nullptr);
    const auto target = library.currentLayerTarget(group);
    const auto original = fixture.source.prepareCrossSection(MorphPosition(0.f, 0.23f, 0.72f), duration);
    REQUIRE(original.status == Status::Ready);

    MeshPresetCatalog<EnvelopeMesh> catalog("env");
    catalog.appendDirectory(juce::File(juce::String(CYCLE_SOURCE_DIR) + "/content/mesh/envelope/scratch"));
    const auto entry = std::find_if(catalog.entries().begin(), catalog.entries().end(), [](const auto& item) {
        return item.file.getFileNameWithoutExtension() == "brass-decay";
    });
    REQUIRE(entry != catalog.entries().end());
    auto* candidate = entry->preview.get();
    REQUIRE(candidate != nullptr);
    auto* graphic = fixture.source.envelopeRasterizer(group);
    MorphPosition held(0.31f, 0.23f, 0.15f);
    REQUIRE(held.blue.setTargetValue(0.72f));
    graphic->setMorphPosition(held);
    graphic->setNoiseSeed(713);
    graphic->setLowresCurves(true);
    graphic->setWantOneSamplePerCycle(true);
    EnvRasterizer legacy(*graphic);
    legacy.setMesh(candidate);
    legacy.performUpdate(Update);
    fixture.resetUpdates();
    const auto fills = fixture.engine.guideRuntime().preparationCount();
    const auto bakes = fixture.engine.guideRuntime().waveformPreparationCount();
    const auto work = MeshOperationDiagnostics::counts();

    REQUIRE(library.beginPreviewMesh(target, candidate));
    REQUIRE_FALSE(fixture.source.preparedBinding(target, candidate, duration));
    const auto preview = fixture.source.bindAndUpdate(target, candidate, duration);
    REQUIRE(preview.status == Status::Ready);
    REQUIRE(&preview.snapshot.intercepts() != &original.snapshot.intercepts());
    requireLegacyEnvelope(preview, legacy);
    REQUIRE(library.getCurrentEnvMesh(group) == durable);
    REQUIRE_FALSE(fixture.source.isBoundTo(candidate));
    REQUIRE_FALSE(fixture.source.isBoundTo(durable));
    // Cross-point preparation itself resets Time in both callers. The chooser
    // must retain the original update's state without an extra target pull.
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        REQUIRE(graphic->getMorphPosition()[dimension].getCurrentValue()
                == legacy.getMorphPosition()[dimension].getCurrentValue());
        REQUIRE(graphic->getMorphPosition()[dimension].getTargetValue()
                == legacy.getMorphPosition()[dimension].getTargetValue());
    }
    REQUIRE(graphic->getMorphPosition().blue.getCurrentValue() == held.blue.getCurrentValue());
    REQUIRE(graphic->getMorphPosition().blue.getTargetValue() == held.blue.getTargetValue());
    REQUIRE(graphic->wantsOneSamplePerCycle());
    // Original performUpdate bypasses Updateable::update and its wrapper hooks.
    // The owning raw snapshot and legacy comparison above prove preparation.
    fixture.requireUpdates(group, 0);

    {
        CountingGuideProvider provider(fixture.repo());
        const auto prepared = fixture.source.preparedBinding(target, candidate, duration);
        REQUIRE(prepared.has_value());
        REQUIRE(&prepared->snapshot.intercepts() == &preview.snapshot.intercepts());
        REQUIRE(prepared->snapshot.waveY().get() == preview.snapshot.waveY().get());
        REQUIRE(prepared->loopStart == preview.loopStart);
        REQUIRE(prepared->sustain == preview.sustain);
        REQUIRE_FALSE(fixture.source.preparedBinding(target, durable, duration));
        REQUIRE(provider.begins == 0);
        REQUIRE(provider.ends == 0);
        REQUIRE(provider.reads == 0);
    }

    fixture.source.bindMesh(group, durable);
    const auto rebound = graphic->snapshotView();
    REQUIRE(&rebound.intercepts() == &preview.snapshot.intercepts());
    fixture.requireUpdates(group, 0);
    REQUIRE(library.endPreviewMesh(target, candidate));
    REQUIRE_FALSE(fixture.source.preparedBinding(target, candidate, duration));
    const auto restored = fixture.source.bindAndUpdate(target, durable, duration);
    REQUIRE(restored.status == Status::Ready);
    REQUIRE(&restored.snapshot.intercepts() != &preview.snapshot.intercepts());
    REQUIRE(fixture.source.isBoundTo(durable));
    fixture.requireUpdates(group, 0);
    catalog.clear();
    requireSameSnapshot(preview.snapshot, legacy.snapshotView());
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == fills);
    REQUIRE(fixture.engine.guideRuntime().waveformPreparationCount() == bakes);
    requireNoOwnedCopiesOrSerialization(work);
}

TEST_CASE("Selected authored envelope publications match the original rasterizer products in all four paths",
          "[cycle][envelope-graphic-source][parity]") {
    Fixture fixture;
    fixture.openAuthoredPreset();
    MorphPosition position(0.8f, 0.23f, 0.15f);
    REQUIRE(position.blue.setTargetValue(0.72f));
    REQUIRE(position.blue.getCurrentValue() != position.blue.getTargetValue());

    for (int group : groups) {
        CAPTURE(group);
        fixture.currentGroup() = group;
        const int selected = fixture.library().getLayerGroup(group).size() - 1;
        REQUIRE(selected >= 0);
        fixture.library().setCurrentIndex(group, selected);
        fixture.initialiseLayer(group);
        if (group == LayerGroups::GroupVolume) {
            auto* mesh = fixture.library().getCurrentEnvMesh(group);
            REQUIRE(mesh != nullptr);
            REQUIRE(mesh->getCubes().size() >= 4);
            mesh->loopCubes.insert(mesh->getCubes().front());
        }
        auto* props = fixture.library().getCurrentEnvProps(group);
        if (props != nullptr) {
            props->active = false;
            props->logarithmic = true;
            props->tempoSync = true;
            props->dynamic = true;
            props->global = true;
            props->scale = -4;
        }
        EnvRasterizer legacy(&fixture.engine.guideRuntime(), "OriginalEnvelope2DCrossSection");
        if (auto* graphic = fixture.source.envelopeRasterizer(group)) {
            legacy = *graphic;
            prepareLegacyEnvelope(legacy, fixture.library().getCurrentEnvMesh(group), position);
        }
        fixture.resetUpdates();
        const auto actual = fixture.source.prepareCrossSection(position, duration);
        REQUIRE(actual.status == Status::Ready);
        REQUIRE(actual.group == group);
        REQUIRE(actual.layer == selected);
        REQUIRE(actual.bipolar == (group == LayerGroups::GroupPitch || group == LayerGroups::GroupWavePitch));
        REQUIRE(actual.envelope == (group != LayerGroups::GroupWavePitch));
        REQUIRE(actual.duration.voiceLengthSeconds == duration.voiceLengthSeconds);
        REQUIRE(actual.duration.beats == duration.beats);
        REQUIRE(position.time.getCurrentValue() == 0.8f);
        REQUIRE(position.blue.getCurrentValue() == 0.15f);
        REQUIRE(position.blue.getTargetValue() == 0.72f);
        fixture.requireUpdates(group, 1);

        if (actual.envelope) {
            REQUIRE_FALSE(actual.active);
            REQUIRE(actual.logarithmic);
            REQUIRE(actual.tempoSync);
            REQUIRE(actual.dynamic);
            REQUIRE(actual.global);
            REQUIRE(actual.scale == -4);
            REQUIRE(actual.effectiveScale == 0.25f);
            requireLegacyEnvelope(actual, legacy);
            if (group == LayerGroups::GroupVolume) {
                REQUIRE(actual.loopStart >= 0.f);
                REQUIRE(actual.sustain > actual.loopStart);
                REQUIRE(actual.end > actual.sustain);
            }
        } else {
            FXRasterizer legacyFx(&fixture.repo(), "OriginalWavePitch2DCrossSection");
            legacyFx.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
            legacyFx.setMesh(fixture.library().getEffectiveMesh(group));
            legacyFx.performUpdate(Update);
            requireSameSnapshot(actual.snapshot, legacyFx.snapshotView());
            REQUIRE(actual.loopStart == -1.f);
            REQUIRE(actual.sustain == -1.f);
        }
        const auto captured = fixture.source.snapshotCurrent(duration);
        REQUIRE(&captured.snapshot.intercepts() == &actual.snapshot.intercepts());
        REQUIRE(captured.loopStart == actual.loopStart);
        REQUIRE(captured.sustain == actual.sustain);
        fixture.requireUpdates(group, 1);
    }
}

TEST_CASE("Envelope source refuses missing guides and meshes instead of publishing stale or Volume data",
          "[cycle][envelope-graphic-source][availability]") {
    Fixture fixture;
    fixture.currentGroup() = LayerGroups::GroupScratch;
    auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupScratch);
    REQUIRE(mesh != nullptr);
    REQUIRE_FALSE(mesh->getCubes().empty());
    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = 0;
    const MorphPosition position(0.7f, 0.3f, 0.4f);
    REQUIRE_FALSE(fixture.engine.guideRuntime().isAvailable(0));
    auto unavailable = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(unavailable.status == Status::GuidesUnavailable);
    REQUIRE_FALSE(unavailable.snapshot.isSampleable());
    fixture.requireUpdates(-1, 0);

    fixture.engine.guideRuntime().prepareAllTables();
    const auto ready = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(ready.status == Status::Ready);
    fixture.requireUpdates(LayerGroups::GroupScratch, 1);
    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = 100;
    unavailable = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(unavailable.status == Status::GuidesUnavailable);
    REQUIRE_FALSE(unavailable.snapshot.isSampleable());
    REQUIRE(unavailable.snapshot.waveY().empty());
    const auto capturedUnavailable = fixture.source.snapshotCurrent({ 8.f, 4 });
    REQUIRE(capturedUnavailable.status == Status::GuidesUnavailable);
    REQUIRE_FALSE(capturedUnavailable.snapshot.isSampleable());
    REQUIRE(capturedUnavailable.snapshot.waveY().empty());
    fixture.requireUpdates(LayerGroups::GroupScratch, 1);

    fixture.repo().setGuideCurveProvider(nullptr);
    const auto nullGuides = fixture.source.prepareCrossSection(position, duration);
    const auto capturedNullGuides = fixture.source.snapshotCurrent(duration);
    fixture.repo().setGuideCurveProvider(&fixture.engine.guideRuntime());
    REQUIRE(nullGuides.status == Status::GuidesUnavailable);
    REQUIRE(capturedNullGuides.status == Status::GuidesUnavailable);
    REQUIRE(capturedNullGuides.snapshot.waveY().empty());
    fixture.requireUpdates(LayerGroups::GroupScratch, 1);

    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = 0;
    mesh->getCubes().push_back(nullptr);
    const auto malformed = fixture.source.prepareCrossSection(position, duration);
    mesh->getCubes().pop_back();
    REQUIRE(malformed.status == Status::GuidesUnavailable);
    REQUIRE(malformed.snapshot.waveY().empty());

    auto& layer = fixture.library().getCurrentLayer(LayerGroups::GroupScratch);
    layer.mesh = nullptr;
    const auto missing = fixture.source.prepareCrossSection(position, duration);
    layer.mesh = mesh;
    REQUIRE(missing.status == Status::MissingMesh);
    REQUIRE_FALSE(missing.snapshot.isSampleable());
    Mesh wrongType;
    layer.mesh = &wrongType;
    const auto invalidMesh = fixture.source.prepareCrossSection(position, duration);
    const auto capturedInvalidMesh = fixture.source.snapshotCurrent(duration);
    layer.mesh = mesh;
    REQUIRE(invalidMesh.status == Status::MissingMesh);
    REQUIRE(capturedInvalidMesh.status == Status::MissingMesh);
    REQUIRE(capturedInvalidMesh.snapshot.waveY().empty());
    auto& group = fixture.library().getLayerGroup(LayerGroups::GroupScratch);
    const int previousLayer = group.current;
    group.current = 1000;
    const auto invalidLayer = fixture.source.prepareCrossSection(position, duration);
    const auto capturedInvalidLayer = fixture.source.snapshotCurrent(duration);
    group.current = previousLayer;
    REQUIRE(invalidLayer.status == Status::MissingMesh);
    REQUIRE(capturedInvalidLayer.status == Status::MissingMesh);
    REQUIRE(capturedInvalidLayer.snapshot.waveY().empty());
    fixture.currentGroup() = -17;
    const auto invalid = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(invalid.status == Status::InvalidGroup);
    REQUIRE(invalid.group == -17);
    REQUIRE_FALSE(invalid.snapshot.isSampleable());
    fixture.requireUpdates(LayerGroups::GroupScratch, 1);

    fixture.currentGroup() = LayerGroups::GroupScratch;
    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = -1;
    fixture.repo().setGuideCurveProvider(nullptr);
    const auto noGuidesNeeded = fixture.source.prepareCrossSection(position, duration);
    fixture.repo().setGuideCurveProvider(&fixture.engine.guideRuntime());
    REQUIRE(noGuidesNeeded.status == Status::Ready);
    fixture.requireUpdates(LayerGroups::GroupScratch, 2);
}

TEST_CASE("Last-prepared envelope reads retain authored products without accessing guides or preparing growing meshes",
          "[cycle][envelope-graphic-source][prepared-read][cost]") {
    Fixture fixture;
    fixture.openAuthoredPreset();
    fixture.currentGroup() = LayerGroups::GroupVolume;
    auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
    auto* unrelated = fixture.library().getCurrentMesh(LayerGroups::GroupTime);
    REQUIRE(mesh != nullptr);
    REQUIRE(unrelated != nullptr);
    REQUIRE_FALSE(mesh->getCubes().empty());
    mesh->loopCubes.insert(mesh->getCubes().front());
    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = 0;
    REQUIRE(fixture.engine.guideRuntime().isAvailable(0));
    const MorphPosition position(0.8f, 0.23f, 0.72f);
    const auto original = fixture.source.prepareCrossSection(position, duration);
    REQUIRE(original.status == Status::Ready);
    REQUIRE(original.loopStart >= 0.f);
    REQUIRE(original.sustain > original.loopStart);
    REQUIRE(original.end > original.sustain);
    const int initialCubes = mesh->getNumCubes();
    const auto fills = fixture.engine.guideRuntime().preparationCount();
    const auto bakes = fixture.engine.guideRuntime().waveformPreparationCount();
    auto* originalProvider = fixture.repo().getGuideCurveProviderPtr();

    {
        // Forwarding preserves real tables, but cannot certify GuideCurveRuntime readiness.
        // Strict capture must reject it; last-prepared reads must never access it.
        CountingGuideProvider provider(fixture.repo());
        const auto strict = fixture.source.snapshotCurrent(duration);
        REQUIRE(strict.status == Status::GuidesUnavailable);
        REQUIRE(strict.snapshot.waveY().empty());
        const auto rejected = fixture.source.prepareCrossSection(position, duration);
        REQUIRE(rejected.status == Status::GuidesUnavailable);
        REQUIRE(rejected.snapshot.waveY().empty());
        REQUIRE(provider.begins == 2);
        REQUIRE(provider.ends == 2);
        REQUIRE(provider.reads == 0);

        for (int extra : { 0, 64 }) {
            CAPTURE(extra);
            while (mesh->getNumCubes() < initialCubes + extra) {
                mesh->addCube(new VertCube(mesh));
                unrelated->addCube(new VertCube(unrelated));
            }
            const auto before = MeshOperationDiagnostics::counts();
            for (int paint = 0; paint < 8; ++paint) {
                const EnvelopeGraphicSource::Duration changedDuration { 3.f + static_cast<float>(paint), 4 };
                const auto prepared = fixture.source.preparedCurrent(changedDuration);
                REQUIRE(prepared.status == Status::Ready);
                REQUIRE(prepared.group == original.group);
                REQUIRE(prepared.layer == original.layer);
                REQUIRE(&prepared.snapshot.intercepts() == &original.snapshot.intercepts());
                REQUIRE(prepared.snapshot.waveX().get() == original.snapshot.waveX().get());
                REQUIRE(prepared.snapshot.waveY().get() == original.snapshot.waveY().get());
                REQUIRE(prepared.loopStart == original.loopStart);
                REQUIRE(prepared.sustain == original.sustain);
                REQUIRE(prepared.end == original.end);
                REQUIRE(prepared.duration.voiceLengthSeconds == changedDuration.voiceLengthSeconds);
                REQUIRE(provider.begins == 2);
                REQUIRE(provider.ends == 2);
                REQUIRE(provider.reads == 0);
            }
            if (MeshOperationDiagnostics::enabled()) {
                requireNoOwnedCopiesOrSerialization(before);
                REQUIRE(MeshOperationDiagnostics::counts().vertexCopies == before.vertexCopies);
            }
            fixture.requireUpdates(LayerGroups::GroupVolume, 1);
            REQUIRE(fixture.engine.guideRuntime().preparationCount() == fills);
            REQUIRE(fixture.engine.guideRuntime().waveformPreparationCount() == bakes);
        }
    }
    REQUIRE(fixture.repo().getGuideCurveProviderPtr() == originalProvider);
}

TEST_CASE("Prepared envelope metadata refreshes current flags without changing the owning sample publication",
          "[cycle][envelope-graphic-source][metadata][ownership]") {
    Fixture fixture;
    fixture.engine.guideRuntime().prepareAllTables();
    fixture.currentGroup() = LayerGroups::GroupVolume;
    const auto original = fixture.source.prepareCrossSection(MorphPosition(0.f, 0.3f, 0.4f), duration);
    REQUIRE(original.status == Status::Ready);
    auto* props = fixture.library().getCurrentEnvProps(LayerGroups::GroupVolume);
    REQUIRE(props != nullptr);
    props->active = !original.active;
    props->logarithmic = !original.logarithmic;
    props->tempoSync = !original.tempoSync;
    props->dynamic = !original.dynamic;
    props->global = !original.global;
    props->scale = -4;
    fixture.repo().get<Settings>("Settings").getGlobalSetting(AppSettings::DrawScales) = original.drawScales ? 0 : 1;
    const auto guidePrepares = fixture.engine.guideRuntime().preparationCount();
    const auto refreshed = fixture.source.snapshotCurrent({ 9.f, 4 });
    REQUIRE(refreshed.status == Status::Ready);
    REQUIRE(&refreshed.snapshot.intercepts() == &original.snapshot.intercepts());
    REQUIRE(refreshed.snapshot.waveX().get() == original.snapshot.waveX().get());
    REQUIRE(refreshed.snapshot.waveY().get() == original.snapshot.waveY().get());
    REQUIRE(refreshed.loopStart == original.loopStart);
    REQUIRE(refreshed.sustain == original.sustain);
    REQUIRE(refreshed.end == original.end);
    REQUIRE(refreshed.active != original.active);
    REQUIRE(refreshed.logarithmic != original.logarithmic);
    REQUIRE(refreshed.tempoSync != original.tempoSync);
    REQUIRE(refreshed.dynamic != original.dynamic);
    REQUIRE(refreshed.global != original.global);
    REQUIRE(refreshed.drawScales != original.drawScales);
    REQUIRE(refreshed.scale == -4);
    REQUIRE(refreshed.effectiveScale == 0.25f);
    REQUIRE(refreshed.duration.voiceLengthSeconds == 9.f);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guidePrepares);
    fixture.requireUpdates(LayerGroups::GroupVolume, 1);
}

TEST_CASE("Envelope graphical refresh is local and old publications survive later refresh and mesh retirement",
          "[cycle][envelope-graphic-source][cost][ownership]") {
    PresetPreparationProof::requireMeshDiagnostics();
    Fixture fixture;
    fixture.engine.guideRuntime().prepareAllTables();
    fixture.currentGroup() = LayerGroups::GroupVolume;
    const auto before = MeshOperationDiagnostics::counts();
    const auto guideFills = fixture.engine.guideRuntime().preparationCount();
    const auto guideBakes = fixture.engine.guideRuntime().waveformPreparationCount();
    EnvRasterizer audio(&fixture.engine.guideRuntime(), "IndependentSmoothedAudioEnvelope");
    audio.setMorphPosition(MorphPosition(0.f, 0.2f, 0.1f));
    audio.updateValue(CommonEnums::BlueDim, 0.9f);
    REQUIRE(audio.getMorphPosition().blue.getCurrentValue() == 0.1f);
    REQUIRE(audio.getMorphPosition().blue.getTargetValue() == 0.9f);
    const auto old = fixture.source.prepareCrossSection(MorphPosition(0.4f, 0.2f, 0.3f), duration);
    REQUIRE(old.status == Status::Ready);
    requireNoOwnedCopiesOrSerialization(before);
    fixture.requireUpdates(LayerGroups::GroupVolume, 1);
    const auto afterSmall = MeshOperationDiagnostics::counts();
    const std::vector<float> oldX(old.snapshot.waveX().begin(), old.snapshot.waveX().end());
    const std::vector<float> oldY(old.snapshot.waveY().begin(), old.snapshot.waveY().end());

    for (int index = 0; index < 32; ++index) {
        REQUIRE(fixture.library().addLayer(LayerGroups::GroupTime));
        REQUIRE(fixture.library().addLayer(LayerGroups::GroupScratch));
    }
    const auto beforeLarge = MeshOperationDiagnostics::counts();
    const auto same = fixture.source.prepareCrossSection(MorphPosition(0.9f, 0.2f, 0.3f), duration);
    requireSameSnapshot(same.snapshot, old.snapshot);
    requireNoOwnedCopiesOrSerialization(beforeLarge);
    const auto afterLarge = MeshOperationDiagnostics::counts();
    REQUIRE(afterLarge.vertexCopies - beforeLarge.vertexCopies == afterSmall.vertexCopies - before.vertexCopies);
    fixture.requireUpdates(LayerGroups::GroupVolume, 2);

    for (int index = 0; index < 8; ++index) {
        const EnvelopeGraphicSource::Duration changedDuration { 3.f + static_cast<float>(index), 4 };
        const auto painted = fixture.source.snapshotCurrent(changedDuration);
        REQUIRE(&painted.snapshot.intercepts() == &same.snapshot.intercepts());
        REQUIRE(painted.duration.voiceLengthSeconds == changedDuration.voiceLengthSeconds);
        REQUIRE(painted.duration.beats == changedDuration.beats);
        REQUIRE(painted.loopStart == same.loopStart);
        REQUIRE(painted.sustain == same.sustain);
    }
    fixture.requireUpdates(LayerGroups::GroupVolume, 2);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guideFills);
    REQUIRE(fixture.engine.guideRuntime().waveformPreparationCount() == guideBakes);
    REQUIRE(audio.getMorphPosition().blue.getCurrentValue() == 0.1f);
    REQUIRE(audio.getMorphPosition().blue.getTargetValue() == 0.9f);
    audio.getMorphPosition().update(128);
    REQUIRE(audio.getMorphPosition().blue.getCurrentValue() > 0.1f);
    REQUIRE(audio.getMorphPosition().blue.getCurrentValue() < 0.9f);

    auto& layer = fixture.library().getCurrentLayer(LayerGroups::GroupVolume);
    auto* props = fixture.library().getCurrentEnvProps(LayerGroups::GroupVolume);
    REQUIRE(props != nullptr);
    props->logarithmic = !old.logarithmic;
    for (auto* vertex : layer.mesh->getVerts()) {
        vertex->values[Vertex::Amp] *= 0.5f;
    }
    const auto changed = fixture.source.prepareCrossSection(MorphPosition(0.f, 0.2f, 0.3f), duration);
    REQUIRE(changed.status == Status::Ready);
    REQUIRE(changed.logarithmic != old.logarithmic);
    REQUIRE_FALSE(std::equal(oldY.begin(), oldY.end(), changed.snapshot.waveY().begin(), changed.snapshot.waveY().end()));
    fixture.library().destroyLayer(layer, false);
    REQUIRE(std::equal(oldX.begin(), oldX.end(), old.snapshot.waveX().begin(), old.snapshot.waveX().end()));
    REQUIRE(std::equal(oldY.begin(), oldY.end(), old.snapshot.waveY().begin(), old.snapshot.waveY().end()));
    requireNoOwnedCopiesOrSerialization(beforeLarge);
}
