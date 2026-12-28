#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../CycleMorphDocument.h"
#include "../CyclePresetPreparation.h"
#include "../GraphicProductsSource.h"
#include "../SpectrumGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

namespace {
    using Source = TimeGraphicSource;
    using Status = Source::Status;
    constexpr int group = LayerGroups::GroupTime;

    struct Fixture {
        Fixture() : source(engine.repository()) {
            engine.initialiseCold(1);
            engine.constructVisualDsp();
            engine.constructGraphicRasterizers();
            engine.initialiseGraphicServices();
            grid = std::make_unique<GraphicProductsSource>(repo());
        }

        SingletonRepo& repo() { return engine.repository(); }
        MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
        Settings& settings() { return repo().get<Settings>("Settings"); }
        VisualDsp& visual() { return repo().get<VisualDsp>("VisualDsp"); }
        GraphicRasterizer& rasterizer() { return repo().get<TimeRasterizer>("TimeRasterizer"); }

        void load(const char* name = "SimpleBass") {
            const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name + ".cyc");
            REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
            engine.guideRuntime().prepareAllTables();
            CyclePresetPreparation(repo()).prepareEffectMeshes();
            REQUIRE(grid->prepare(40).status == GraphicProductsSource::Status::Ready);
        }

        ColdBootstrapProof::PrivateHome home;
        juce::ScopedJuceInitialiser_GUI events;
        CycleEngineBootstrap engine;
        Source source;
        std::unique_ptr<GraphicProductsSource> grid;
    };

    std::vector<float> values(Buffer<float> input) {
        return input.empty() ? std::vector<float> {} : std::vector<float>(input.get(), input.get() + input.size());
    }

    void requireSame(const Rasterization::SnapshotView& actual, const Rasterization::SnapshotView& expected) {
        REQUIRE(actual.isSampleable() == expected.isSampleable());
        REQUIRE(values(actual.waveX()) == values(expected.waveX()));
        REQUIRE(values(actual.waveY()) == values(expected.waveY()));
        REQUIRE(actual.zeroIndex() == expected.zeroIndex());
        REQUIRE(actual.oneIndex() == expected.oneIndex());
        REQUIRE(actual.intercepts().size() == expected.intercepts().size());
        for (std::size_t index = 0; index < actual.intercepts().size(); ++index) {
            REQUIRE(actual.intercepts()[index].x == expected.intercepts()[index].x);
            REQUIRE(actual.intercepts()[index].y == expected.intercepts()[index].y);
        }
    }

    void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }
}

TEST_CASE("Authored Time admission works in the cold engine without graphical services",
          "[cycle][time-source][admission][cold]") {
    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    auto& repo = engine.repository();
    const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc");
    REQUIRE(repo.get<Document>("Document").open(file.getFullPathName()));
    Source source(repo);
    const auto ready = source.inspectCurrent();
    REQUIRE(ready.status == Status::Ready);
    REQUIRE(ready.layer == 0);
    REQUIRE_FALSE(ready.snapshot.isSampleable());
    REQUIRE(source.counts().crossSections == 0);
    auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getCurrentMesh(group);
    mesh->getCubes()[0]->guideCurveChans[Vertex::Amp] = 127;
    REQUIRE(source.inspectCurrent().status == Status::GuidesUnavailable);
    REQUIRE(source.counts().crossSections == 0);
}

TEST_CASE("Time configure preserves startup binding seed and numeric preparation boundaries",
          "[cycle][time-source][startup]") {
    Fixture f;
    f.rasterizer().setNoiseSeed(18391);
    const auto initial = f.rasterizer().snapshotView();
    REQUIRE(f.source.configure() == &f.rasterizer());
    REQUIRE(f.rasterizer().getNoiseSeed() == 18391);
    REQUIRE_FALSE(f.rasterizer().canRasterizeWaveform());
    requireSame(f.rasterizer().snapshotView(), initial);
    REQUIRE(f.source.counts().guideChecks == 0);
    REQUIRE(f.source.counts().crossSections == 0);
}

TEST_CASE("Authored Time cross sections match the original selected graphical rasterizer in sample view too",
          "[cycle][time-source][parity][draw-wave]") {
    for (const char* preset : { "SimpleBass", "Cello" }) {
        DYNAMIC_SECTION(preset) {
            Fixture f;
            f.load(preset);
            for (int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
                f.engine.morphDocument().setPrimaryDimension(axis);
                REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
                // Independent original graphical sequence, retaining its existing seed.
                f.rasterizer().setMesh(f.library().getEffectiveMesh(group));
                f.rasterizer().pullModPositionAndAdjust();
                f.rasterizer().getMorphPosition().updateToTarget();
                f.rasterizer().performUpdate(Update);
                const auto original = f.rasterizer().snapshotView();
                const auto frames = f.grid->publication();
                const auto counts = f.grid->counts();
                const auto guides = f.engine.guideRuntime().preparationCount();
                const auto actual = f.source.prepareCrossSection();
                REQUIRE(actual.status == Status::Ready);
                REQUIRE(actual.primaryAxis == axis);
                REQUIRE(actual.active == f.library().getCurrentProps(group)->active);
                requireSame(actual.snapshot, original);
                f.settings().getGlobalSetting(AppSettings::DrawWave) = 1;
                requireSame(f.source.prepareCrossSection().snapshot, original);
                f.settings().getGlobalSetting(AppSettings::DrawWave) = 0;
                REQUIRE(f.grid->counts().stages == counts.stages);
                REQUIRE(f.grid->publication().columns == frames.columns);
                REQUIRE(f.grid->publication().timeColumns == frames.timeColumns);
                REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
            }
        }
    }
}

TEST_CASE("Time layer selection retains original morph and applies its layer seed independently of playback",
          "[cycle][time-source][selection][seed]") {
    Fixture f;
    f.load();
    REQUIRE(f.library().addLayer(group));
    const int layerIndex = f.library().getLayerGroup(group).size() - 1;
    f.library().getMesh(group, layerIndex)->deepCopy(f.library().getMesh(group, 0));
    f.library().setCurrentIndex(group, layerIndex);
    auto position = f.engine.morphDocument().getMorphPosition();
    position.time.setValueDirect(0.37f);
    f.rasterizer().setMorphPosition(position);
    // Frozen Waveform3D::layerChanged order: bind, layer seed, update; no morph pull.
    f.rasterizer().setMesh(f.library().getCurrentMesh(group));
    f.rasterizer().setNoiseSeed(layerIndex * 104729);
    f.rasterizer().update(Update);
    const auto expected = f.rasterizer().snapshotView();
    REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, 0.81));
    const auto selected = f.source.prepareLayerSelection();
    REQUIRE(selected.status == Status::Ready);
    REQUIRE(f.rasterizer().getNoiseSeed() == layerIndex * 104729);
    REQUIRE(f.rasterizer().getMorphPosition().time.getTargetValue() == 0.37f);
    requireSame(selected.snapshot, expected);
    f.source.prepareCrossSection();
    REQUIRE(f.rasterizer().getNoiseSeed() == layerIndex * 104729);
    REQUIRE(f.rasterizer().getMorphPosition().time.getTargetValue() == 0.81f);
}

TEST_CASE("Time primary updates preserve playback seeds without copying or preparing unrelated products",
          "[cycle][time-source][primary][complexity]") {
    for (int unrelated : { 0, 12 }) {
        Fixture f;
        f.load();
        f.library().getCurrentProps(group)->scratchChan = CommonEnums::Null;
        const auto initial = f.source.prepareCrossSection();
        const auto saved = values(initial.snapshot.waveY());
        const auto frames = f.grid->publication();
        const auto stages = f.grid->counts().stages;
        for (int index = 0; index < unrelated; ++index) {
            REQUIRE(f.library().addLayer(group));
            auto* mesh = f.library().getLayerGroup(group).layers.back().mesh;
            for (int cube = 0; cube < 16; ++cube) {
                auto* added = new VertCube(mesh);
                added->guideCurveChans[Vertex::Amp] = 127;
                mesh->addCube(added);
            }
        }
        const auto copies = MeshOperationDiagnostics::counts();
        const auto guides = f.engine.guideRuntime().preparationCount();
        const auto before = f.source.counts();
        const auto magnitude = f.repo().get<SpectRasterizer>("SpectRasterizer").snapshotView();
        const auto phase = f.repo().get<PhaseRasterizer>("PhaseRasterizer").snapshotView();
        constexpr std::array<float, 2> positions { 0.4f, 0.9f };
        constexpr std::array<int, 2> seeds { 5016, 11286 };
        for (std::size_t index = 0; index < positions.size(); ++index) {
            REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, positions[index]));
            const auto actual = f.source.preparePrimaryPosition(positions[index]);
            REQUIRE(actual.status == Status::Ready);
            REQUIRE(f.rasterizer().getNoiseSeed() == seeds[index]);
            REQUIRE(f.source.counts().crossSections == before.crossSections + index + 1);
            REQUIRE(f.source.counts().guideChecks == before.guideChecks + index + 1);
            REQUIRE(f.grid->counts().stages == stages);
            REQUIRE(f.grid->publication().columns == frames.columns);
            REQUIRE(f.grid->publication().timeColumns == frames.timeColumns);
            const auto nextMagnitude = f.repo().get<SpectRasterizer>("SpectRasterizer").snapshotView();
            const auto nextPhase = f.repo().get<PhaseRasterizer>("PhaseRasterizer").snapshotView();
            REQUIRE(nextMagnitude.waveY().get() == magnitude.waveY().get());
            REQUIRE(nextPhase.waveY().get() == phase.waveY().get());
            REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
            requireNoCopies(copies);
        }
        REQUIRE(values(initial.snapshot.waveY()) == saved);
        const auto beforeRejected = f.source.counts();
        REQUIRE(f.source.preparePrimaryPosition(0.3f).status == Status::SourceUnavailable);
        REQUIRE(f.source.counts().guideChecks == beforeRejected.guideChecks);
        REQUIRE(f.source.counts().crossSections == beforeRejected.crossSections);
    }
}

TEST_CASE("Time Scratch use and dependency eligibility retain the original primary-axis policy",
          "[cycle][time-source][scratch][dependencies]") {
    Fixture f;
    f.load();
    auto* props = f.library().getCurrentProps(group);
    props->scratchChan = 0;
    auto* scratch = f.library().getEnvProps(LayerGroups::GroupScratch, 0);
    scratch->active = true;
    scratch->tempoSync = false;
    scratch->logarithmic = false;
    scratch->scale = 1;
    f.library().rebuildLayerDependencies(LayerGroups::GroupScratch);
    REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, 0.43));
    for (int axis : { Vertex::Time, Vertex::Red }) {
        f.engine.morphDocument().setPrimaryDimension(axis);
        REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
        REQUIRE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupScratch) == (axis == Vertex::Time));
        REQUIRE_FALSE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupVolume));
        REQUIRE(f.source.prepareCrossSection().status == Status::Ready);
        const float expected = axis == Vertex::Time ? f.visual().getScratchPosition(0) : 0.43f;
        REQUIRE(f.rasterizer().getMorphPosition().time.getTargetValue() == expected);
    }
    const auto old = f.source.preparedCurrent().snapshot;
    const auto counts = f.source.counts();
    f.library().getCurrentMesh(group)->getCubes()[0]->guideCurveChans[Vertex::Amp] = 127;
    REQUIRE(f.source.prepareCrossSection().status == Status::GuidesUnavailable);
    REQUIRE(f.source.counts().crossSections == counts.crossSections);
    requireSame(f.source.preparedCurrent().snapshot, old);
}

TEST_CASE("Captured playback facts preserve direct C1 seeds across ordered Scratch route changes",
          "[cycle][time-source][playback-capture][scratch-route][seed]") {
    using Playback = Cycle::Rasterization::GraphicPlaybackPreparation;
    for (const bool primaryFirst : { true, false }) {
        DYNAMIC_SECTION("primary before routing=" << primaryFirst) {
            Fixture actual;
            Fixture original;
            for (auto* fixture : { &actual, &original }) {
                fixture->load("Cello");
                fixture->engine.morphDocument().setPrimaryDimension(Vertex::Time);
                auto& owner = fixture->repo().get<OscillatorLayerState>("OscillatorLayerState");
                owner.setScratch(owner.snapshot(group).target, owner.scratchTarget(CommonEnums::Null));
                REQUIRE(fixture->grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
                        == GraphicProductsSource::Status::Ready);
                REQUIRE(fixture->source.prepareCrossSection().status == Status::Ready);
                SpectrumGraphicSource(fixture->repo()).prepareCrossSection();
            }
            const auto route = [](Fixture& fixture) {
                auto& owner = fixture.repo().get<OscillatorLayerState>("OscillatorLayerState");
                REQUIRE(owner.setScratch(owner.snapshot(group).target, owner.scratchTarget(0)));
            };
            const auto originalPrimary = [](Fixture& fixture) {
                // Original synchronous PlaybackPanel::doPostCallback order.
                Playback::update(fixture.rasterizer(), Playback::Domain::Time);
                Playback::update(fixture.repo().get<SpectRasterizer>("SpectRasterizer"), Playback::Domain::Magnitude);
                Playback::update(fixture.repo().get<PhaseRasterizer>("PhaseRasterizer"), Playback::Domain::Phase);
            };
            if (!primaryFirst) {
                route(actual);
                route(original);
                REQUIRE(original.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
                        == GraphicProductsSource::Status::Ready);
                original.source.prepareCrossSection();
            }
            REQUIRE(actual.engine.morphDocument().setValue(Vertex::Time, 0.43));
            REQUIRE(original.engine.morphDocument().setValue(Vertex::Time, 0.43));
            const auto beforeCapture = actual.grid->counts();
            const auto beforeCopies = MeshOperationDiagnostics::counts();
            const auto tables = actual.engine.guideRuntime().preparationCount();
            const auto captured = Playback::capture(actual.repo());
            REQUIRE(captured.contexts[0].scratchChannel == (primaryFirst ? CommonEnums::Null : 0));
            REQUIRE(actual.grid->counts().stages == beforeCapture.stages);
            REQUIRE(actual.grid->counts().copiedSamples == beforeCapture.copiedSamples);
            REQUIRE(actual.grid->counts().timeCopiedSamples == beforeCapture.timeCopiedSamples);
            requireNoCopies(beforeCopies);
            originalPrimary(original);
            if (primaryFirst) {
                route(actual);
                route(original);
                REQUIRE(original.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
                        == GraphicProductsSource::Status::Ready);
                original.source.prepareCrossSection();
            }
            REQUIRE(actual.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
                    == GraphicProductsSource::Status::Ready);
            const auto ready = actual.grid->counts();
            Playback::applySeeds(actual.repo(), captured);
            const auto prepared = actual.source.preparePrimaryPositionWithEstablishedSeeds(0.43f);
            REQUIRE(prepared.status == Status::Ready);
            requireSame(prepared.snapshot, original.source.preparedCurrent().snapshot);
            const char* roleNames[] { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" };
            for (const auto* name : roleNames) {
                REQUIRE(actual.repo().get<GraphicRasterizer>(name).getNoiseSeed()
                        == original.repo().get<GraphicRasterizer>(name).getNoiseSeed());
            }
            if (primaryFirst) {
                REQUIRE(actual.rasterizer().getNoiseSeed() == 5392);
            }
            const auto originalSpectrum = SpectrumGraphicSource(original.repo()).preparedCurrent();
            const auto preparedSpectrum = SpectrumGraphicSource(actual.repo())
                    .preparePrimaryPositionWithEstablishedSeeds(0.43f);
            REQUIRE(preparedSpectrum.status == originalSpectrum.status);
            requireSame(preparedSpectrum.snapshot, originalSpectrum.snapshot);
            REQUIRE(actual.rasterizer().getNoiseSeed() == original.rasterizer().getNoiseSeed());
            REQUIRE(actual.grid->counts().stages == ready.stages);
            REQUIRE(actual.grid->counts().copiedSamples == ready.copiedSamples);
            REQUIRE(actual.grid->counts().timeCopiedSamples == ready.timeCopiedSamples);
            REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
            requireNoCopies(beforeCopies);
        }
    }
}

TEST_CASE("Established playback seed readers validate progress and guides before changing any role",
          "[cycle][time-source][playback-capture][admission]") {
    using Playback = Cycle::Rasterization::GraphicPlaybackPreparation;
    Fixture fixture;
    fixture.load();
    REQUIRE(fixture.engine.morphDocument().setValue(Vertex::Time, 0.4f));
    const auto captured = Playback::capture(fixture.repo());
    Playback::applySeeds(fixture.repo(), captured);
    const auto original = fixture.source.preparePrimaryPositionWithEstablishedSeeds(0.4f);
    const auto before = fixture.source.counts();
    const auto seed = fixture.rasterizer().getNoiseSeed();
    REQUIRE(fixture.source.preparePrimaryPositionWithEstablishedSeeds(0.9f).status == Status::SourceUnavailable);
    REQUIRE(fixture.source.counts().guideChecks == before.guideChecks);
    REQUIRE(fixture.source.counts().crossSections == before.crossSections);
    fixture.library().getCurrentMesh(group)->getCubes()[0]->guideCurveChans[Vertex::Amp] = 127;
    REQUIRE(fixture.source.preparePrimaryPositionWithEstablishedSeeds(0.4f).status == Status::GuidesUnavailable);
    REQUIRE(fixture.source.counts().crossSections == before.crossSections);
    REQUIRE(fixture.rasterizer().getNoiseSeed() == seed);
    requireSame(fixture.source.preparedCurrent().snapshot, original.snapshot);
}

TEST_CASE("Captured Scratch lookup defers prior inputs while retaining the primary event's channel and coordinate",
          "[cycle][time-source][playback-capture][pending-input][scratch-route]") {
    using Playback = Cycle::Rasterization::GraphicPlaybackPreparation;
    for (const bool pendingInputs : { true, false }) {
        DYNAMIC_SECTION("prior Scratch preparation pending=" << pendingInputs) {
            Fixture fixture;
            fixture.load("Cello");
            fixture.engine.morphDocument().setPrimaryDimension(Vertex::Time);
            auto& owner = fixture.repo().get<OscillatorLayerState>("OscillatorLayerState");
            owner.setScratch(owner.snapshot(group).target, owner.scratchTarget(0));
            REQUIRE(fixture.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(fixture.engine.morphDocument().setValue(Vertex::Red, 0.83f));
            REQUIRE(fixture.engine.morphDocument().setValue(Vertex::Time, 0.43f));
            const auto beforeCapture = fixture.grid->counts();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto captured = Playback::capture(fixture.repo(), pendingInputs);
            REQUIRE(captured.scratchInputsPending == pendingInputs);
            REQUIRE(captured.contexts[0].scratchChannel == 0);
            REQUIRE(fixture.grid->counts().stages == beforeCapture.stages);
            REQUIRE(fixture.grid->counts().timeCopiedSamples == beforeCapture.timeCopiedSamples);
            REQUIRE(fixture.grid->counts().copiedSamples == beforeCapture.copiedSamples);
            requireNoCopies(copies);

            const char* roles[] { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" };
            std::array<int, 3> seeds;
            std::array<MorphPosition, 3> morphs;
            const auto originalPrimary = [&] {
                for (std::size_t index = 0; index < seeds.size(); ++index) {
                    auto& role = fixture.repo().get<GraphicRasterizer>(roles[index]);
                    Playback::pullAndSeed(role, static_cast<Playback::Domain>(index));
                    seeds[index] = role.getNoiseSeed();
                    morphs[index] = role.getMorphPosition();
                }
            };
            originalPrimary();
            const auto immediateSeeds = seeds;
            REQUIRE(fixture.grid->prepare(40, GraphicProductsSource::Refresh::All).status
                    == GraphicProductsSource::Status::Ready);
            if (pendingInputs) {
                originalPrimary();
                REQUIRE(seeds != immediateSeeds);
            }

            // Later semantic inputs cannot replace the captured routing or axis.
            REQUIRE(owner.setScratch(owner.snapshot(group).target, owner.scratchTarget(CommonEnums::Null)));
            fixture.engine.morphDocument().setPrimaryDimension(Vertex::Blue);
            REQUIRE(fixture.engine.morphDocument().setValue(Vertex::Blue, 0.64f));
            Playback::applySeeds(fixture.repo(), captured);
            for (std::size_t index = 0; index < seeds.size(); ++index) {
                auto& role = fixture.repo().get<GraphicRasterizer>(roles[index]);
                REQUIRE(role.getNoiseSeed() == seeds[index]);
                for (int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
                    REQUIRE(role.getMorphPosition()[axis].getTargetValue() == morphs[index][axis].getTargetValue());
                }
            }
        }
    }
}

TEST_CASE("Time parameter detail uses the original interpolation lifecycle and restores its full product",
          "[cycle][time-source][source-parameters][detail]") {
    Fixture fixture;
    fixture.load("Cello");
    const auto full = fixture.grid->publication().timeColumns;
    const auto guides = fixture.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto before = fixture.grid->counts();
    fixture.source.setParameterDetail(true);
    REQUIRE(fixture.rasterizer().isDetailReduced());
    REQUIRE(fixture.grid->counts().stages == before.stages);
    REQUIRE(fixture.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
            == GraphicProductsSource::Status::Ready);
    REQUIRE(fixture.grid->publication().timeColumns->detailReduced);
    fixture.source.setParameterDetail(false);
    REQUIRE_FALSE(fixture.rasterizer().isDetailReduced());
    REQUIRE(fixture.grid->prepare(40, GraphicProductsSource::Refresh::Unison).status
            == GraphicProductsSource::Status::Ready);
    const auto restored = fixture.grid->publication().timeColumns;
    REQUIRE_FALSE(restored->detailReduced);
    REQUIRE(restored->samples == full->samples);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guides);
    requireNoCopies(copies);
}
