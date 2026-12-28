#include <array>
#include <memory>
#include <optional>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>
#include <Util/LogRegions.h>
#include <Util/ScopedFunction.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../CycleMorphDocument.h"
#include "../CyclePresetPreparation.h"
#include "../GraphicProductsSource.h"
#include "../SpectrumGraphicSource.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

namespace {
    using Source = SpectrumGraphicSource;
    using Status = Source::Status;
    using Snapshot = Rasterization::SnapshotView;
    constexpr int spect = LayerGroups::GroupSpect;
    constexpr int phase = LayerGroups::GroupPhase;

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
        GraphicRasterizer& rasterizer(int group) {
            return repo().get<GraphicRasterizer>(group == spect ? "SpectRasterizer" : "PhaseRasterizer");
        }

        void load(const char* name = "SimpleBass") {
            const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name + ".cyc");
            REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
            engine.guideRuntime().prepareAllTables();
            CyclePresetPreparation(repo()).prepareEffectMeshes();
            settings().getGlobalSetting(AppSettings::DrawWave) = 0;
            settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 1;
        }

        ColdBootstrapProof::PrivateHome home;
        juce::ScopedJuceInitialiser_GUI events;
        CycleEngineBootstrap engine;
        Source source;
        std::unique_ptr<GraphicProductsSource> grid;
    };

    std::vector<float> samples(Buffer<float> buffer) {
        if (buffer.empty()) {
            return {};
        }
        return { buffer.get(), buffer.get() + buffer.size() };
    }

    void requireSame(const Snapshot& actual, const Snapshot& expected) {
        REQUIRE(actual.isSampleable() == expected.isSampleable());
        REQUIRE(samples(actual.waveX()) == samples(expected.waveX()));
        REQUIRE(samples(actual.waveY()) == samples(expected.waveY()));
        REQUIRE(actual.zeroIndex() == expected.zeroIndex());
        REQUIRE(actual.oneIndex() == expected.oneIndex());
        REQUIRE(actual.intercepts().size() == expected.intercepts().size());
        REQUIRE(actual.colorPoints().size() == expected.colorPoints().size());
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

TEST_CASE("Spectrum source publishes the original authored cross-section, not the processed bars",
          "[cycle][spectrum-source][parity]") {
    Fixture f;
    f.load();
    REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
    const auto grid = f.grid->publication().columns;
    const auto gridCounts = f.grid->counts();
    const auto before = MeshOperationDiagnostics::counts();
    const auto fills = f.engine.guideRuntime().preparationCount();
    const auto magnitude = f.source.prepareCrossSection();
    REQUIRE(magnitude.status == Status::Ready);
    REQUIRE(magnitude.group == spect);
    REQUIRE(magnitude.layer == 0);
    REQUIRE(magnitude.bipolar);
    REQUIRE(magnitude.magnitude);
    REQUIRE(magnitude.active == f.library().getCurrentProps(spect)->active);
    REQUIRE(magnitude.frequencyMinimum == -0.5f);
    REQUIRE(magnitude.frequencyMaximum == 1.5f);
    REQUIRE(magnitude.phaseScale == grid->phaseScale);
    REQUIRE(magnitude.midiKey == f.engine.morphDocument().getCurrentMidiKey());
    // Independent pre-extraction C1 capture: SimpleBass, Time axis, key 60, PostFX.
    REQUIRE(magnitude.snapshot.waveY().size() == 192);
    REQUIRE(magnitude.snapshot.intercepts()[0].x == 0.3860248029232025f);
    REQUIRE(magnitude.snapshot.intercepts()[0].y == 0.5106382966041565f);
    REQUIRE(magnitude.snapshot.zeroIndex() == 45);
    REQUIRE(magnitude.snapshot.oneIndex() == 140);
    REQUIRE(grid->records[0].count != magnitude.snapshot.waveY().size());
    const auto column = f.visual().getFreqColumn(0.f, true);
    const auto authored = f.rasterizer(spect).sampler();
    REQUIRE(authored.isSampleable());
    const auto harmonicRamp = f.repo().get<LogRegions>("LogRegions").getRegion(grid->records[0].midiKey);
    const int harmonic = column.size() / 2;
    REQUIRE(authored.sampleAt(harmonicRamp[harmonic]) != column[harmonic]);

    f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 0;
    const auto phases = f.source.prepareCrossSection();
    REQUIRE(phases.status == Status::Ready);
    REQUIRE(phases.group == phase);
    REQUIRE_FALSE(phases.magnitude);
    REQUIRE(phases.bipolar);
    REQUIRE(phases.snapshot.waveY().size() == 224);
    REQUIRE(phases.snapshot.zeroIndex() == 39);
    REQUIRE(phases.snapshot.oneIndex() == 176);
    REQUIRE(phases.snapshot.intercepts()[0].y == 0.5001108050346375f);
    REQUIRE(f.rasterizer(phase).getRequest().scalingMode == Rasterization::PointScalingMode::Unipolar);

    REQUIRE(f.grid->counts().stages == gridCounts.stages);
    REQUIRE(f.grid->publication().columns == grid);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
    requireNoCopies(before);
}

TEST_CASE("Spectrum configuration preserves bindings and authored bipolarity follows the selected mode",
          "[cycle][spectrum-source][configuration]") {
    Fixture f;
    f.load();
    const auto original = f.source.prepareCrossSection();
    const auto counts = f.source.counts();
    const auto fills = f.engine.guideRuntime().preparationCount();
    REQUIRE(f.library().addLayer(spect));
    f.library().setCurrentIndex(spect, 1);
    REQUIRE(f.source.configure() == &f.rasterizer(spect));
    requireSame(f.rasterizer(spect).snapshotView(), original.snapshot);
    for (int group : { spect, phase }) {
        REQUIRE(f.rasterizer(group).getRequest().dims.x == Vertex::Phase);
        REQUIRE(f.rasterizer(group).getRequest().dims.y == Vertex::Amp);
    }
    REQUIRE(f.source.counts().crossSections == counts.crossSections);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
    REQUIRE(f.source.prepareCrossSection().status == Status::Empty);
    f.library().setCurrentIndex(spect, 0);

    auto* props = f.library().getCurrentProps(spect);
    props->mode = static_cast<int>(OscillatorLayerState::Mode::Additive);
    props->active = false;
    const auto additive = f.source.prepareCrossSection();
    REQUIRE(additive.status == Status::Ready);
    REQUIRE_FALSE(additive.bipolar);
    REQUIRE_FALSE(additive.active);
    REQUIRE_FALSE(f.source.isCurrentActive());
    requireSame(additive.snapshot, original.snapshot);
    props->mode = static_cast<int>(OscillatorLayerState::Mode::Subtractive);
    REQUIRE(f.source.prepareCrossSection().bipolar);
    f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 0;
    REQUIRE(f.source.prepareCrossSection().bipolar);
}

TEST_CASE("Two live spectrum morph updates prepare only the current authored mesh independent of unrelated data",
          "[cycle][spectrum-source][morph][complexity]") {
    for (int unrelated : { 0, 12 }) {
        DYNAMIC_SECTION("unrelated layers=" << unrelated) {
            Fixture f;
            f.load("AcidStab");
            REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
            for (int index = 0; index < unrelated; ++index) {
                REQUIRE(f.library().addLayer(LayerGroups::GroupTime));
                auto* mesh = f.library().getLayerGroup(LayerGroups::GroupTime).layers.back().mesh;
                for (int cube = 0; cube < 16; ++cube) {
                    auto* unrelatedCube = new VertCube(mesh);
                    unrelatedCube->guideCurveChans[Vertex::Amp] = 127;
                    mesh->addCube(unrelatedCube);
                }
            }
            const auto time = f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView();
            const auto phases = f.rasterizer(phase).snapshotView();
            const auto grid = f.grid->publication().columns;
            const auto stageCounts = f.grid->counts().stages;
            const auto fills = f.engine.guideRuntime().preparationCount();
            const auto before = MeshOperationDiagnostics::counts();
            const auto original = f.source.prepareCrossSection();
            auto previous = samples(original.snapshot.waveY());
            const auto counts = f.source.counts();
            int updates = 0;
            for (double position : { 0.25, 0.75 }) {
                REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, position));
                const auto publication = f.source.prepareCrossSection();
                REQUIRE(publication.status == Status::Ready);
                const int scratch = f.library().getCurrentProps(spect)->scratchChan;
                REQUIRE(scratch >= 0);
                REQUIRE(float(f.rasterizer(spect).getMorphPosition().time) == f.visual().getScratchPosition(scratch));
                const auto next = samples(publication.snapshot.waveY());
                REQUIRE(next != previous);
                previous = next;
                ++updates;
                REQUIRE(f.source.counts().crossSections == counts.crossSections + updates);
                REQUIRE(f.source.counts().guideChecks == counts.guideChecks + updates);
                REQUIRE(f.grid->counts().stages == stageCounts);
                REQUIRE(f.grid->publication().columns == grid);
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
                requireSame(f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView(), time);
                requireSame(f.rasterizer(phase).snapshotView(), phases);
                requireNoCopies(before);
            }
            REQUIRE(samples(original.snapshot.waveY()) != previous);
        }
    }
}

TEST_CASE("Spectrum guide admission rejects only unavailable selected dependencies without preparing resources",
          "[cycle][spectrum-source][admission]") {
    Fixture f;
    f.load();
    const auto original = f.source.prepareCrossSection();
    auto* mesh = f.library().getCurrentMesh(spect);
    REQUIRE_FALSE(mesh->getCubes().empty());
    auto& channel = mesh->getCubes()[0]->guideCurveChans[Vertex::Amp];
    const auto oldChannel = channel;
    channel = f.engine.guideRuntime().size() + 7;
    const auto before = f.source.counts();
    const auto fills = f.engine.guideRuntime().preparationCount();
    const auto unavailable = f.source.prepareCrossSection();
    REQUIRE(unavailable.status == Status::GuidesUnavailable);
    REQUIRE_FALSE(unavailable.snapshot.isSampleable());
    REQUIRE(f.source.counts().crossSections == before.crossSections);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
    requireSame(f.rasterizer(spect).snapshotView(), original.snapshot);
    channel = oldChannel;
    REQUIRE(f.source.prepareCrossSection().status == Status::Ready);

    channel = 0;
    REQUIRE(f.library().addLayer(LayerGroups::GroupGuideCurve));
    REQUIRE(f.engine.guideRuntime().ensureGuideCount());
    REQUIRE_FALSE(f.engine.guideRuntime().isAvailable(0));
    REQUIRE(f.source.prepareCrossSection().status == Status::GuidesUnavailable);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);

    f.settings().getGlobalSetting(AppSettings::DrawWave) = 1;
    const auto counts = f.source.counts();
    REQUIRE(f.source.prepareCrossSection().status == Status::UnsupportedDrawWave);
    REQUIRE(f.source.counts().guideChecks == counts.guideChecks);
    REQUIRE(f.source.counts().crossSections == counts.crossSections);
}

TEST_CASE("Spectrum publications retain numeric lifetime through selection, preview and document restoration",
          "[cycle][spectrum-source][ownership]") {
    Source::Publication retained;
    std::vector<float> frozen;
    {
        Fixture f;
        f.load();
        retained = f.source.prepareCrossSection();
        frozen = samples(retained.snapshot.waveY());
        REQUIRE(f.library().addLayer(spect));
        f.library().setCurrentIndex(spect, 1);
        REQUIRE(f.source.prepareCrossSection().status == Status::Empty);
        f.library().setCurrentIndex(spect, 0);
        requireSame(f.source.prepareCrossSection().snapshot, retained.snapshot);
        const auto counts = f.source.counts();
        requireSame(f.source.preparedCurrent().snapshot, retained.snapshot);
        REQUIRE(f.source.counts().crossSections == counts.crossSections);

        Fixture preview;
        preview.load("AcidStab");
        f.library().beginPreviewMesh(spect, preview.library().getCurrentMesh(spect));
        const auto previewed = f.source.prepareCrossSection();
        REQUIRE(previewed.status == Status::Ready);
        REQUIRE(samples(previewed.snapshot.waveY()) != frozen);
        f.library().endPreviewMesh(spect);
        requireSame(f.source.prepareCrossSection().snapshot, retained.snapshot);
        f.load("AcidStab");
        const auto restored = f.source.prepareCrossSection();
        REQUIRE(samples(restored.snapshot.waveY()) != frozen);
        f.load();
        requireSame(f.source.prepareCrossSection().snapshot, retained.snapshot);
    }
    REQUIRE(retained.snapshot.isSampleable());
    REQUIRE(samples(retained.snapshot.waveY()) == frozen);
}

TEST_CASE("Spectrum local preparation retains graphic seeds and axis policy without changing audio morph targets",
          "[cycle][spectrum-source][configuration][morph]") {
    Fixture f;
    f.load("31BMI");
    REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
    for (int group : { spect, phase }) {
        f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group == spect ? 1 : 0;
        auto& rasterizer = f.rasterizer(group);
        rasterizer.setNoiseSeed(23);
        rasterizer.setLowResCurves(true);
        rasterizer.setCalcDepthDimensions(false);
        const auto scaling = rasterizer.getRequest().scalingMode;
        const auto fills = f.engine.guideRuntime().preparationCount();
        for (int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            f.engine.morphDocument().setPrimaryDimension(axis);
            for (double value : { 0.25, 0.75 }) {
                f.engine.morphDocument().setValue(axis, value);
                const auto position = f.engine.morphDocument().getMorphPosition();
                // Original mode binding -> MorphUpdate pull -> Interactor::updateDspSync.
                rasterizer.setMesh(f.library().getEffectiveMesh(group));
                rasterizer.pullModPositionAndAdjust();
                rasterizer.performUpdate(Update);
                const auto original = rasterizer.snapshotView();
                const auto publication = f.source.prepareCrossSection();
                CAPTURE(group, axis, value);
                REQUIRE(publication.status == (original.isSampleable() ? Status::Ready : Status::Empty));
                requireSame(publication.snapshot, original);
                REQUIRE(publication.group == group);
                REQUIRE(publication.primaryAxis == axis);
                REQUIRE(rasterizer.getRequest().primaryViewDimension == axis);
                REQUIRE(rasterizer.getRequest().noiseSeed == 23);
                REQUIRE(rasterizer.getRequest().lowResCurves);
                REQUIRE_FALSE(rasterizer.getRequest().calcDepthDimensions);
                REQUIRE(rasterizer.getRequest().scalingMode == scaling);
                REQUIRE(f.engine.morphDocument().getMorphPosition()[axis].getCurrentValue()
                        == position[axis].getCurrentValue());
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
            }
        }
    }
}

TEST_CASE("Spectrum layer selection preserves the original graphical morph and seed while ignoring preview meshes",
          "[cycle][spectrum-source][selection][original-lifecycle][preview]") {
    for (int group : { spect, phase }) {
        for (bool previewing : { false, true }) {
            CAPTURE(group, previewing);
            Fixture f;
            f.load();
            REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
            f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group == spect ? 1 : 0;
            auto* mesh = f.library().getCurrentMesh(group);
            Mesh preview;
            ScopedLambda previewScope([] {}, [&] {
                if (previewing) {
                    f.library().endPreviewMesh(group);
                }
                preview.destroy();
            });
            if (previewing) {
                preview.deepCopy(mesh);
                preview.getCubes()[0]->guideCurveChans[Vertex::Amp] = 127;
                f.library().beginPreviewMesh(group, &preview);
            }
            auto& rasterizer = f.rasterizer(group);
            auto position = f.engine.morphDocument().getMorphPosition();
            position.time.setValueDirect(0.37f);
            rasterizer.setMorphPosition(position);
            rasterizer.setNoiseSeed(713);
            // Original Spectrum3D::layerChanged -> Interactor::getMesh is durable.
            rasterizer.setMesh(mesh);
            rasterizer.performUpdate(Update);
            const auto expected = rasterizer.snapshotView();
            REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, 0.81));
            const auto grid = f.grid->publication();
            const auto stages = f.grid->counts().stages;
            const auto tables = f.engine.guideRuntime().preparationCount();
            const auto work = f.source.counts();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto actual = f.source.prepareLayerSelection();
            REQUIRE(actual.status == Status::Ready);
            requireSame(actual.snapshot, expected);
            REQUIRE(rasterizer.getMorphPosition().time.getCurrentValue() == 0.37f);
            REQUIRE(rasterizer.getMorphPosition().time.getTargetValue() == 0.37f);
            REQUIRE(rasterizer.getNoiseSeed() == 713);
            REQUIRE(f.engine.morphDocument().getValue(Vertex::Time) == 0.81f);
            REQUIRE(f.source.counts().crossSections == work.crossSections + 1);
            REQUIRE(f.source.counts().guideChecks == work.guideChecks + 1);
            REQUIRE(f.grid->publication().columns == grid.columns);
            REQUIRE(f.grid->publication().timeColumns == grid.timeColumns);
            REQUIRE(f.grid->counts().stages == stages);
            REQUIRE(f.engine.guideRuntime().preparationCount() == tables);
            requireNoCopies(copies);
            if (previewing) {
                REQUIRE(f.source.prepareCrossSection().status == Status::GuidesUnavailable);
            } else {
                REQUIRE(f.source.prepareCrossSection().status == Status::Ready);
                REQUIRE(rasterizer.getMorphPosition().time.getTargetValue() == 0.81f);
            }
        }
    }
}

TEST_CASE("Spectral reorder coalesces the original durable selection and duplicate delegate update without changing primary event order",
          "[cycle][spectrum-source][reorder][original-lifecycle][event-order]") {
    enum class Order { Move, PrimaryThenMove, MoveThenPrimary };
    using Playback = Cycle::Rasterization::GraphicPlaybackPreparation;
    constexpr float progress = 0.43f;
    const auto roles = [](Fixture& fixture) {
        return std::array<GraphicRasterizer*, 3> { &fixture.repo().get<TimeRasterizer>("TimeRasterizer"),
                &fixture.rasterizer(spect), &fixture.rasterizer(phase) };
    };
    const auto initialise = [&](Fixture& fixture, int group, int selected) {
        fixture.load("Downfall");
        fixture.engine.morphDocument().setPrimaryDimension(Vertex::Time);
        fixture.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
        fixture.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group == spect ? 1 : 0;
        REQUIRE(fixture.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
        fixture.library().setCurrentIndex(group, selected);
        auto position = fixture.engine.morphDocument().getMorphPosition();
        position.time.setValueDirect(0.17f);
        position.time.setTargetValue(0.37f);
        for (auto* rasterizer : roles(fixture)) {
            rasterizer->setMorphPosition(position);
            rasterizer->setNoiseSeed(713);
        }
        REQUIRE(fixture.source.prepareLayerSelection().status == Status::Ready);
    };
    const auto originalPrimary = [&](Fixture& fixture) {
        REQUIRE(fixture.engine.morphDocument().setValue(Vertex::Time, progress));
        // Frozen original PlaybackPanel role order and seed scales, independently
        // invoking the pre-existing rasterizer input and render entrypoints.
        constexpr std::array<int, 3> scales { 12541, 33947, 94121 };
        const auto rasterizers = roles(fixture);
        for (std::size_t index = 0; index < rasterizers.size(); ++index) {
            auto& rasterizer = *rasterizers[index];
            rasterizer.pullModPositionAndAdjust();
            rasterizer.setNoiseSeed(int(rasterizer.getMorphPosition().time.getTargetValue() * scales[index]));
            rasterizer.performUpdate(Update);
        }
    };

    for (int group : { spect, phase }) {
        for (int movement : { -1, 1 }) {
            for (auto order : { Order::Move, Order::PrimaryThenMove, Order::MoveThenPrimary }) {
                CAPTURE(group, movement, int(order));
                Fixture actual;
                Fixture original;
                const int selected = movement > 0 ? 0 : 1;
                const int destination = selected + movement;
                initialise(actual, group, selected);
                initialise(original, group, selected);
                std::optional<Playback::Captured> captured;
                const auto work = actual.source.counts();
                const auto gridWork = actual.grid->counts();
                const auto time = actual.grid->publication().timeColumns;
                const auto tables = actual.engine.guideRuntime().preparationCount();
                const auto dependencies = actual.library().dependencyRebuildCount();
                const auto copies = MeshOperationDiagnostics::counts();
                if (order == Order::PrimaryThenMove) {
                    originalPrimary(original);
                    REQUIRE(actual.engine.morphDocument().setValue(Vertex::Time, progress));
                    captured = Playback::capture(actual.repo());
                }

                // Original SelectorPanel: select destination, swap full slots,
                // then Spectrum3D::layerChanged binds the durable selected mesh.
                original.library().setCurrentIndex(group, destination);
                original.library().moveLayer(group, selected, destination);
                auto& reference = original.rasterizer(group);
                reference.setMesh(original.library().getCurrentMesh(group));
                reference.performUpdate(Update);
                const auto first = reference.snapshotView();
                // Outer SourceSpectrum3D marks SpectDelegate before spectProc.
                reference.performUpdate(Update);
                requireSame(reference.snapshotView(), first);
                REQUIRE(original.grid->prepare(40, GraphicProductsSource::Refresh::Spectrum).status
                        == GraphicProductsSource::Status::Ready);

                actual.library().setCurrentIndex(group, destination);
                actual.library().moveLayer(group, selected, destination);
                if (order == Order::MoveThenPrimary) {
                    originalPrimary(original);
                    REQUIRE(actual.engine.morphDocument().setValue(Vertex::Time, progress));
                    captured = Playback::capture(actual.repo());
                }
                REQUIRE(actual.grid->prepare(40, GraphicProductsSource::Refresh::Spectrum).status
                        == GraphicProductsSource::Status::Ready);
                if (captured) {
                    Playback::applySeeds(actual.repo(), *captured);
                }
                const auto publication = order == Order::MoveThenPrimary
                        ? actual.source.preparePrimaryPositionWithEstablishedSeeds(progress)
                        : actual.source.prepareLayerSelection();
                REQUIRE(publication.status == Status::Ready);
                requireSame(publication.snapshot, reference.snapshotView());
                const auto rasterizers = roles(actual);
                const auto references = roles(original);
                for (std::size_t index = 0; index < rasterizers.size(); ++index) {
                    REQUIRE(rasterizers[index]->getNoiseSeed() == references[index]->getNoiseSeed());
                    const auto& position = rasterizers[index]->getMorphPosition();
                    const auto& expected = references[index]->getMorphPosition();
                    REQUIRE(position.time.getCurrentValue() == expected.time.getCurrentValue());
                    REQUIRE(position.time.getTargetValue() == expected.time.getTargetValue());
                }
                REQUIRE(actual.source.counts().crossSections == work.crossSections + 1);
                REQUIRE(actual.source.counts().guideChecks == work.guideChecks + 1);
                REQUIRE(actual.grid->counts().publications == gridWork.publications + 1);
                REQUIRE(actual.grid->counts().stages[0] == gridWork.stages[0]);
                for (std::size_t stage = 1; stage < gridWork.stages.size(); ++stage) {
                    REQUIRE(actual.grid->counts().stages[stage] == gridWork.stages[stage] + 1);
                }
                // Spectrum/IFFT/FX republishes selected-stage processed Time;
                // its authored Time preparation and admission remain unchanged.
                REQUIRE(actual.grid->publication().timeColumns != time);
                REQUIRE(actual.grid->counts().timeCopiedSamples == gridWork.timeCopiedSamples
                        + actual.grid->publication().timeColumns->samples.size());
                REQUIRE(actual.grid->counts().sourceLayerVisits[0] == gridWork.sourceLayerVisits[0]);
                REQUIRE(actual.grid->counts().sourceGeometryValidations[0] == gridWork.sourceGeometryValidations[0]);
                REQUIRE(actual.grid->counts().envelopeGrids == gridWork.envelopeGrids);
                REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
                REQUIRE(actual.library().dependencyRebuildCount() == dependencies);
                requireNoCopies(copies);
            }
        }
    }
}

TEST_CASE("Spectral boundary mover delegate refresh preserves its existing preview binding and exact cached raw product",
          "[cycle][spectrum-source][reorder][boundary][preview]") {
    for (int group : { spect, phase }) {
        for (bool previewing : { false, true }) {
            for (bool up : { false, true }) {
                CAPTURE(group, previewing, up);
                Fixture fixture;
                fixture.load(group == spect ? "Cello" : "Downfall");
                fixture.engine.morphDocument().setPrimaryDimension(Vertex::Time);
                fixture.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
                fixture.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group == spect ? 1 : 0;
                REQUIRE(fixture.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
                const int selected = up ? fixture.library().getLayerGroup(group).size() - 1 : 0;
                fixture.library().setCurrentIndex(group, selected);
                REQUIRE(fixture.source.prepareLayerSelection().status == Status::Ready);
                auto& rasterizer = fixture.rasterizer(group);
                auto position = fixture.engine.morphDocument().getMorphPosition();
                position.time.setValueDirect(0.17f);
                position.time.setTargetValue(0.37f);
                rasterizer.setMorphPosition(position);
                rasterizer.setNoiseSeed(713);
                rasterizer.performUpdate(Update);
                const auto durable = rasterizer.snapshotView();
                Mesh preview;
                ScopedLambda previewScope([] {}, [&] {
                    if (previewing) {
                        fixture.library().endPreviewMesh(group);
                        fixture.source.bindCurrent();
                    }
                    preview.destroy();
                });
                if (previewing) {
                    preview.deepCopy(fixture.library().getCurrentMesh(group));
                    for (auto* vertex : preview.getVerts()) {
                        vertex->values[Vertex::Amp] *= 0.75f;
                    }
                    fixture.library().beginPreviewMesh(group, &preview);
                    fixture.source.bindCurrent();
                    rasterizer.performUpdate(Update);
                    const auto previewed = rasterizer.snapshotView();
                    REQUIRE(samples(previewed.waveY()) != samples(durable.waveY()));
                }
                const auto cached = rasterizer.snapshotView();
                REQUIRE(cached.isSampleable());
                auto* binding = rasterizer.createRenderState().mesh;
                const auto grid = fixture.grid->publication();
                const auto gridWork = fixture.grid->counts();
                const auto sourceWork = fixture.source.counts();
                const auto tables = fixture.engine.guideRuntime().preparationCount();
                const auto dependencies = fixture.library().dependencyRebuildCount();
                const auto copies = MeshOperationDiagnostics::counts();
                // Boundary moveCurrentLayer returns without selecting or swapping;
                // the outer SourceSpectrum3D still renders this existing binding.
                rasterizer.performUpdate(Update);
                REQUIRE(fixture.grid->prepare(40, GraphicProductsSource::Refresh::Spectrum).status
                        == GraphicProductsSource::Status::Ready);
                requireSame(rasterizer.snapshotView(), cached);
                REQUIRE(rasterizer.createRenderState().mesh == binding);
                REQUIRE(rasterizer.getNoiseSeed() == 713);
                REQUIRE(rasterizer.getMorphPosition().time.getCurrentValue() == 0.17f);
                REQUIRE(rasterizer.getMorphPosition().time.getTargetValue() == 0.37f);
                REQUIRE(fixture.library().getCurrentIndex(group) == selected);
                REQUIRE(fixture.grid->publication().timeColumns != grid.timeColumns);
                REQUIRE(fixture.grid->counts().publications == gridWork.publications + 1);
                REQUIRE(fixture.grid->counts().stages[0] == gridWork.stages[0]);
                REQUIRE(fixture.grid->counts().timeCopiedSamples == gridWork.timeCopiedSamples
                        + fixture.grid->publication().timeColumns->samples.size());
                REQUIRE(fixture.grid->counts().sourceLayerVisits[0] == gridWork.sourceLayerVisits[0]);
                REQUIRE(fixture.grid->counts().sourceGeometryValidations[0] == gridWork.sourceGeometryValidations[0]);
                REQUIRE(fixture.grid->counts().envelopeGrids == gridWork.envelopeGrids);
                REQUIRE(fixture.source.counts().crossSections == sourceWork.crossSections);
                REQUIRE(fixture.engine.guideRuntime().preparationCount() == tables);
                REQUIRE(fixture.library().dependencyRebuildCount() == dependencies);
                requireNoCopies(copies);
            }
        }
    }
}

TEST_CASE("Spectrum dependency admission reuses the original indexed Scratch and guide refresh eligibility",
          "[cycle][spectrum-source][dependencies]") {
    Fixture f;
    f.load("AcidStab");
    REQUIRE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupScratch));
    REQUIRE_FALSE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupVolume));
    REQUIRE_FALSE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupPitch));
    const auto fills = f.engine.guideRuntime().preparationCount();
    f.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
    REQUIRE_FALSE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupScratch));
    f.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
    f.library().getCurrentProps(spect)->scratchChan = CommonEnums::Null;
    f.library().rebuildLayerDependencies(LayerGroups::GroupScratch);
    REQUIRE_FALSE(f.source.envelopeAffectsCrossSection(LayerGroups::GroupScratch));
    REQUIRE(f.source.counts().crossSections == 0);
    REQUIRE(f.source.counts().guideChecks == 0);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);

    f.load("Cello");
    f.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
    REQUIRE(f.source.guideAffectsCrossSection());
    f.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
    REQUIRE_FALSE(f.source.guideAffectsCrossSection());
    REQUIRE(f.source.counts().crossSections == 0);
}

TEST_CASE("Selected processed column indexing retains the exact original half-column recipe",
          "[cycle][spectrum-source][column-index]") {
    REQUIRE(VisualDsp::columnIndex(0.f, 0) == -1);
    REQUIRE(VisualDsp::columnIndex(1.f, 0) == -1);
    REQUIRE(VisualDsp::columnIndex(0.8f, 1) == 0);
    constexpr std::array<float, 10> positions { -0.4f, -0.1f, 0.f, 0.285f, 0.286f, 0.571f, 0.572f, 0.857f, 0.858f, 1.f };
    constexpr std::array<int, 10> expected { -1, 0, 0, 0, 1, 1, 2, 2, 3, 3 };
    for (std::size_t index = 0; index < positions.size(); ++index) {
        REQUIRE(VisualDsp::columnIndex(positions[index], 4) == expected[index]);
    }

    Fixture f;
    f.load();
    REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
    const auto stages = f.grid->counts().stages;
    for (int mode : { 1, 0 }) {
        f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = mode;
        const auto& columns = f.visual().getFreqColumns();
        for (float position : { 0.f, 0.125f, 0.5f, 0.875f, 1.f }) {
            const int index = VisualDsp::columnIndex(position, columns.size());
            REQUIRE(index >= 0);
            REQUIRE(f.visual().getFreqColumn(position, mode != 0).get() == columns[std::size_t(index)].get());
        }
    }
    REQUIRE(f.grid->counts().stages == stages);
}

TEST_CASE("Spectrum playback preparation preserves the independent C1 guided Scratch seed lifecycle",
          "[cycle][spectrum-source][playback][parity]") {
    Fixture f;
    f.load("Cello");
    REQUIRE(f.grid->prepare(493).status == GraphicProductsSource::Status::Ready);
    const auto initial = f.source.prepareCrossSection();
    REQUIRE(initial.status == Status::Ready);
    REQUIRE(f.rasterizer(spect).getNoiseSeed() == -1);
    REQUIRE(f.rasterizer(phase).getNoiseSeed() == -1);
    REQUIRE(f.library().getCurrentProps(spect)->scratchChan == 1);
    REQUIRE(f.engine.guideRuntime().parameters(2).noiseLevel > 0.f);
    REQUIRE(initial.snapshot.waveY().size() == 3630);
    const auto frozen = samples(initial.snapshot.waveY());

    // Independent before-C1 binary: Cello, width 493, Time axis, key 53, PostFX.
    constexpr std::array<float, 2> progress { 0.4f, 0.9f };
    constexpr std::array<int, 2> seeds { 24961, 27976 };
    constexpr std::array<float, 2> resolvedTime { 0.735320508480072f, 0.8241152763366699f };
    constexpr std::array<float, 2> curveAnchors { 0.09657574445009232f, 0.09733764827251434f };
    for (std::size_t index = 0; index < progress.size(); ++index) {
        REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, progress[index]));
        const auto staleSeed = f.source.prepareCrossSection();
        const auto seeded = f.source.preparePrimaryPosition(progress[index]);
        REQUIRE(seeded.status == Status::Ready);
        REQUIRE(f.rasterizer(spect).getNoiseSeed() == seeds[index]);
        REQUIRE(f.rasterizer(spect).getMorphPosition().time.getTargetValue() == resolvedTime[index]);
        REQUIRE(seeded.snapshot.waveY().size() == 3630);
        REQUIRE(seeded.snapshot.zeroIndex() == 54);
        REQUIRE(seeded.snapshot.oneIndex() == 3558);
        REQUIRE(seeded.snapshot.waveY()[2000] == Catch::Approx(curveAnchors[index]).margin(0.000001f));
        REQUIRE(samples(seeded.snapshot.waveY()) != samples(staleSeed.snapshot.waveY()));
        const auto unrelatedRefresh = f.source.prepareCrossSection();
        REQUIRE(f.rasterizer(spect).getNoiseSeed() == seeds[index]);
        requireSame(unrelatedRefresh.snapshot, seeded.snapshot);
    }
    REQUIRE(f.rasterizer(phase).getNoiseSeed() == 93772);
    f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 0;
    const auto switched = f.source.prepareCrossSection();
    REQUIRE(switched.status == Status::Ready);
    REQUIRE(f.rasterizer(phase).getNoiseSeed() == 93772);
    REQUIRE(switched.snapshot.waveY().size() == 256);
    REQUIRE(switched.snapshot.zeroIndex() == 52);
    REQUIRE(switched.snapshot.oneIndex() == 216);
    REQUIRE(switched.snapshot.waveY()[100] == Catch::Approx(0.4972752332687378f).margin(0.000001f));
    REQUIRE(samples(initial.snapshot.waveY()) == frozen);
}

TEST_CASE("Two accepted primary moves seed all graphical roles but render only the selected cross-section",
          "[cycle][spectrum-source][playback][complexity]") {
    constexpr std::array<std::array<int, 2>, 4> scenarios {{ { spect, 0 }, { spect, 12 }, { phase, 0 }, { phase, 12 } }};
    for (const auto& scenario : scenarios) {
        const int selected = scenario[0];
        const int unrelated = scenario[1];
        DYNAMIC_SECTION("selected group=" << selected << ", unrelated Time layers=" << unrelated) {
            Fixture f;
            f.load();
            REQUIRE(f.grid->prepare(493).status == GraphicProductsSource::Status::Ready);
            const int otherGroup = selected == spect ? phase : spect;
            f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = otherGroup == spect ? 1 : 0;
            const auto otherFrame = f.source.prepareCrossSection().snapshot;
            f.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = selected == spect ? 1 : 0;
            const auto initial = f.source.prepareCrossSection();
            const auto frozen = samples(initial.snapshot.waveY());
            REQUIRE(f.rasterizer(spect).getNoiseSeed() == -1);
            for (int index = 0; index < unrelated; ++index) {
                REQUIRE(f.library().addLayer(LayerGroups::GroupTime));
                auto* mesh = f.library().getLayerGroup(LayerGroups::GroupTime).layers.back().mesh;
                for (int cube = 0; cube < 16; ++cube) {
                    auto* unrelatedCube = new VertCube(mesh);
                    unrelatedCube->guideCurveChans[Vertex::Amp] = 127;
                    mesh->addCube(unrelatedCube);
                }
            }
            f.library().setCurrentIndex(LayerGroups::GroupTime, 0);
            const auto timeFrame = f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView();
            const auto grid = f.grid->publication().columns;
            const auto stages = f.grid->counts().stages;
            const auto envelopes = f.grid->counts().envelopeGrids;
            const auto fills = f.engine.guideRuntime().preparationCount();
            const auto before = MeshOperationDiagnostics::counts();
            const auto counts = f.source.counts();
            constexpr std::array<float, 2> progress { 0.4f, 0.9f };
            constexpr std::array<int, 2> seeds { 13578, 30552 };
            constexpr std::array<int, 2> phaseSeeds { 37648, 84708 };
            constexpr std::array<int, 2> timeSeeds { 5016, 11286 };
            for (std::size_t index = 0; index < progress.size(); ++index) {
                REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, progress[index]));
                const auto accepted = f.engine.morphDocument().getMorphPosition();
                const auto publication = f.source.preparePrimaryPosition(progress[index]);
                REQUIRE(publication.status == Status::Ready);
                REQUIRE(f.rasterizer(spect).getNoiseSeed() == seeds[index]);
                REQUIRE(f.rasterizer(phase).getNoiseSeed() == phaseSeeds[index]);
                REQUIRE(f.repo().get<TimeRasterizer>("TimeRasterizer").getNoiseSeed() == timeSeeds[index]);
                REQUIRE(publication.snapshot.waveY().size() == (selected == spect ? 192 : 224));
                REQUIRE(f.source.counts().crossSections == counts.crossSections + index + 1);
                REQUIRE(f.source.counts().guideChecks == counts.guideChecks + index + 1);
                REQUIRE(f.grid->counts().stages == stages);
                REQUIRE(f.grid->counts().envelopeGrids == envelopes);
                REQUIRE(f.grid->publication().columns == grid);
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
                const auto time = f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView();
                const auto other = f.rasterizer(otherGroup).snapshotView();
                REQUIRE(time.waveY().get() == timeFrame.waveY().get());
                REQUIRE(other.waveY().get() == otherFrame.waveY().get());
                REQUIRE(f.engine.morphDocument().getMorphPosition().time.getCurrentValue()
                        == accepted.time.getCurrentValue());
                REQUIRE(f.engine.morphDocument().getMorphPosition().time.getTargetValue()
                        == accepted.time.getTargetValue());
                requireNoCopies(before);
            }
            REQUIRE(initial.snapshot.waveY().size() == (selected == spect ? 192 : 224));
            REQUIRE(samples(initial.snapshot.waveY()) == frozen);
        }
    }
}

TEST_CASE("Spectrum primary preparation rejects unsettled progress and unavailable guides before seeding",
          "[cycle][spectrum-source][playback][admission]") {
    Fixture f;
    f.load();
    REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
    const auto original = f.source.prepareCrossSection();
    const auto counts = f.source.counts();
    const auto fills = f.engine.guideRuntime().preparationCount();
    REQUIRE(f.source.preparePrimaryPosition(0.4f).status == Status::SourceUnavailable);
    REQUIRE(f.source.counts().guideChecks == counts.guideChecks);
    REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, 0.4f));
    auto* mesh = f.library().getCurrentMesh(spect);
    mesh->getCubes()[0]->guideCurveChans[Vertex::Amp] = 127;
    REQUIRE(f.source.preparePrimaryPosition(0.4f).status == Status::GuidesUnavailable);
    REQUIRE(f.source.counts().crossSections == counts.crossSections);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
    REQUIRE(f.repo().get<TimeRasterizer>("TimeRasterizer").getNoiseSeed() == -1);
    REQUIRE(f.rasterizer(spect).getNoiseSeed() == -1);
    REQUIRE(f.rasterizer(phase).getNoiseSeed() == -1);
    requireSame(f.source.preparedCurrent().snapshot, original.snapshot);
}

TEST_CASE("Spectral display commands bind the original domain without preparing or mutating audio policy",
          "[cycle][spectrum-source][spectrum-domain][commands]") {
    Fixture f;
    f.load();
    REQUIRE(f.grid->prepare(40).status == GraphicProductsSource::Status::Ready);
    const auto originalMagnitude = f.source.prepareCrossSection();
    const auto originalTime = f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView();
    const auto grid = f.grid->publication();
    const auto before = f.source.counts();
    const auto stages = f.grid->counts().stages;
    const auto guides = f.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    const int magnitudeEnabled = f.settings().getGlobalSetting(AppSettings::FilterEnabled);
    const int phaseEnabled = f.settings().getGlobalSetting(AppSettings::PhaseEnabled);

    const auto phaseMode = f.source.selectDisplayMode(false);
    REQUIRE(phaseMode.changed);
    REQUIRE(phaseMode.rasterizer == &f.rasterizer(phase));
    REQUIRE(f.source.currentGroup() == phase);
    REQUIRE(f.source.counts().crossSections == before.crossSections);
    REQUIRE(f.source.counts().guideChecks == before.guideChecks);
    f.rasterizer(phase).setMesh(nullptr);
    REQUIRE_FALSE(f.source.selectDisplayMode(false));
    REQUIRE_FALSE(f.rasterizer(phase).canRasterizeWaveform());
    REQUIRE(f.source.selectDisplayMode(false, true));
    REQUIRE(f.rasterizer(phase).canRasterizeWaveform());
    const auto originalPhase = f.source.prepareCrossSection();
    REQUIRE(originalPhase.status == Status::Ready);
    // Frozen original SimpleBass phase facts, separate from processed FFT rows.
    REQUIRE(originalPhase.snapshot.waveY().size() == 224);
    REQUIRE(originalPhase.snapshot.intercepts()[0].y == 0.5001108050346375f);
    REQUIRE(f.source.selectDisplayMode(true));
    requireSame(f.source.prepareCrossSection().snapshot, originalMagnitude.snapshot);
    REQUIRE(f.source.selectDisplayMode(false));
    requireSame(f.source.prepareCrossSection().snapshot, originalPhase.snapshot);
    requireSame(f.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView(), originalTime);
    REQUIRE(f.grid->publication().columns == grid.columns);
    REQUIRE(f.grid->publication().timeColumns == grid.timeColumns);
    REQUIRE(f.grid->counts().stages == stages);
    REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
    REQUIRE(f.settings().getGlobalSetting(AppSettings::FilterEnabled) == magnitudeEnabled);
    REQUIRE(f.settings().getGlobalSetting(AppSettings::PhaseEnabled) == phaseEnabled);
    requireNoCopies(copies);
}
