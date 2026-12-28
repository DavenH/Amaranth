#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../CycleMorphDocument.h"
#include "../CycleOscillatorDocument.h"
#include "../CyclePresetPreparation.h"
#include "../EnvelopeGraphicSource.h"
#include "../EnvelopeEditorState.h"
#include "../GraphicProductsSource.h"
#include "../SpectrumGraphicSource.h"
#include "../../Audio/Effects/Unison.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

namespace {
    using Source = GraphicProductsSource;
    using Status = Source::Status;
    using Refresh = Source::Refresh;
    constexpr int width = 40;
    constexpr std::array<int, 3> envelopeGroups {
        LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch
    };

    struct Fixture {
        Fixture() {
            engine.initialiseCold(1);
            engine.constructVisualDsp();
            engine.constructGraphicRasterizers();
            engine.initialiseGraphicServices();
            graphics = std::make_unique<Source>(repo());
        }

        SingletonRepo& repo() { return engine.repository(); }
        MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
        Settings& settings() { return repo().get<Settings>("Settings"); }
        VisualDsp& visual() { return repo().get<VisualDsp>("VisualDsp"); }

        void load(const char* name = "AcidStab") {
            const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name + ".cyc");
            REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
            CyclePresetPreparation(repo()).prepareEffectMeshes();
            settings().getGlobalSetting(AppSettings::DrawWave) = 0;
            settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 1;
            engine.morphDocument().setPrimaryDimension(Vertex::Time);
        }

        // Source trace: FileManager rebinds all envelopes; MorphUpdate.cpp:33-47
        // pulls graphical positions, resets envelope time, then rasterizes all envelopes.
        // CycleUpdater's PostFX edges run Time -> Envelope -> FFT -> FX, not just FFT.
        void prepareC1Trace() {
            const juce::ScopedLock audio(engine.audioSource().getLock());
            const juce::ScopedLock calculation(visual().getCalculationLock());
            const GuideCurveProvider::ScopedAccess access(&engine.guideRuntime());
            const char* names[] { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" };
            const int groups[] { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase };
            for (int index = 0; index < 3; ++index) {
                auto& rasterizer = repo().get<GraphicRasterizer>(names[index]);
                rasterizer.setMesh(library().getEffectiveMesh(groups[index]));
                rasterizer.pullModPositionAndAdjust();
            }
            EnvelopeGraphicSource envelopes(repo());
            envelopes.rebindCurrentMeshes();
            MorphPosition position = engine.morphDocument().getMorphPosition();
            position.resetTime();
            for (int group : envelopeGroups) {
                auto* rasterizer = envelopes.envelopeRasterizer(group);
                rasterizer->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
                rasterizer->setMorphPosition(position);
            }
            visual().rasterizeAllEnvs(width);
            visual().prepareStage(VisualDsp::TimeStage, { width });
            visual().prepareStage(VisualDsp::EnvStage, { width });
            visual().prepareStage(VisualDsp::FFTStage, { width });
            visual().prepareStage(VisualDsp::FXStage, { width });
        }

        ColdBootstrapProof::PrivateHome home;
        juce::ScopedJuceInitialiser_GUI events;
        CycleEngineBootstrap engine;
        std::unique_ptr<Source> graphics;
    };

    void requireProduct(const Source::NumericColumns& product, const std::vector<Column>& expected) {
        REQUIRE(product.records.size() == expected.size());
        std::size_t offset = 0;
        for (std::size_t index = 0; index < expected.size(); ++index) {
            const auto& record = product.records[index];
            const auto& column = expected[index];
            REQUIRE(record.offset == offset);
            REQUIRE(record.count == column.size());
            REQUIRE(record.x == column.x);
            REQUIRE(record.midiKey == column.midiKey);
            const Buffer<float> actual(const_cast<float*>(product.samples.data() + offset), record.count);
            REQUIRE(actual.normDiffL2(column) == 0.f);
            REQUIRE(std::isfinite(actual.normL2()));
            offset += static_cast<std::size_t>(record.count);
        }
        REQUIRE(offset == product.samples.size());
    }

    void requireNoDomainCopies(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }

    void requireNoPreparation(const Source::Counts& before, const Source::Counts& after) {
        REQUIRE(after.envelopeGrids == before.envelopeGrids);
        REQUIRE(after.envelopes == before.envelopes);
        REQUIRE(after.oscillatorValidations == before.oscillatorValidations);
        REQUIRE(after.scratchDependencyQueries == before.scratchDependencyQueries);
        REQUIRE(after.guideDependencyQueries == before.guideDependencyQueries);
        REQUIRE(after.sourceLayerVisits == before.sourceLayerVisits);
        REQUIRE(after.sourceGeometryValidations == before.sourceGeometryValidations);
        REQUIRE(after.stages == before.stages);
        REQUIRE(after.dependencyMeshes == before.dependencyMeshes);
        REQUIRE(after.timeCopiedSamples == before.timeCopiedSamples);
    }

    void prepareC1EnvelopeTrace(Fixture& f, int group) {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        const juce::ScopedLock calculation(f.visual().getCalculationLock());
        const GuideCurveProvider::ScopedAccess access(&f.engine.guideRuntime());
        auto* rasterizer = EnvelopeGraphicSource(f.repo()).envelopeRasterizer(group);
        rasterizer->setMesh(f.library().getCurrentEnvMesh(group));
        rasterizer->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        auto position = f.engine.morphDocument().getMorphPosition();
        position.resetTime();
        rasterizer->setMorphPosition(position);
        rasterizer->performUpdate(Update);
        f.visual().rasterizeEnv(group, width);
        f.visual().prepareStage(VisualDsp::EnvStage, { width });
        f.visual().prepareStage(VisualDsp::FFTStage, { width });
        f.visual().prepareStage(VisualDsp::FXStage, { width });
    }

    void setScratchRoutes(Fixture& f, int affectedGroup) {
        for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            for (auto& layer : f.library().getLayerGroup(group).layers) {
                layer.props->scratchChan = group == affectedGroup ? 0 : CommonEnums::Null;
            }
        }
        f.library().getCurrentEnvProps(LayerGroups::GroupScratch)->active = true;
        f.library().layerChanged(LayerGroups::GroupScratch, -1);
    }

    void addUnrelatedTimeLayers(Fixture& f, int count) {
        for (int index = 0; index < count; ++index) {
            REQUIRE(f.library().addLayer(LayerGroups::GroupTime));
            auto& layer = f.library().getLayerGroup(LayerGroups::GroupTime).layers.back();
            layer.props->active = false;
            for (int cube = 0; cube < 8; ++cube) {
                layer.mesh->addCube(new VertCube(layer.mesh));
            }
        }
    }
}

TEST_CASE("Spectrogram source publishes the source-traced C1 PostFX columns from the single cold engine",
          "[cycle][spectrogram-source][parity]") {
    for (int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        DYNAMIC_SECTION("primary axis=" << axis) {
            Fixture traced;
            Fixture actual;
            traced.load();
            actual.load();
            REQUIRE(actual.settings().getGlobalSetting(AppSettings::ViewStage) == ViewStages::PostFX);
            traced.engine.morphDocument().setPrimaryDimension(axis);
            actual.engine.morphDocument().setPrimaryDimension(axis);
            traced.prepareC1Trace();

            // Deliberately retain the wrong bindings/positions, as another editor may do.
            EnvelopeGraphicSource envelopes(actual.repo());
            for (int group : envelopeGroups) {
                auto* rasterizer = envelopes.envelopeRasterizer(group);
                rasterizer->setMesh(static_cast<EnvelopeMesh*>(nullptr));
                rasterizer->setMorphPosition(MorphPosition(0.9f, 0.8f, 0.7f));
            }
            const auto morph = actual.engine.morphDocument().snapshot();
            const auto fills = actual.engine.guideRuntime().preparationCount();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto publication = actual.graphics->prepare(width);
            REQUIRE(publication.status == Status::Ready);
            REQUIRE(publication.columns != nullptr);
            REQUIRE(publication.columns->magnitude);
            REQUIRE(publication.columns->stage == ViewStages::PostFX);
            REQUIRE(publication.columns->phaseScale == traced.visual().getPhaseScaleFactor());
            requireProduct(*publication.columns, traced.visual().getFreqColumns());
            REQUIRE(actual.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 1, 1, 1 });
            REQUIRE(actual.engine.morphDocument().snapshot().values == morph.values);
            REQUIRE(actual.engine.guideRuntime().preparationCount() == fills);
            for (int group : envelopeGroups) {
                REQUIRE(envelopes.envelopeRasterizer(group)->getCurrentMesh() == actual.library().getCurrentEnvMesh(group));
            }
            if (axis == Vertex::Red) {
                REQUIRE(publication.columns->records.front().count > publication.columns->records.back().count);
                REQUIRE(publication.columns->records.front().midiKey < publication.columns->records.back().midiKey);
            }
            traced.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 0;
            actual.settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 0;
            const auto phases = actual.graphics->prepare(width);
            REQUIRE(phases.status == Status::Ready);
            REQUIRE_FALSE(phases.columns->magnitude);
            requireProduct(*phases.columns, traced.visual().getFreqColumns());
            REQUIRE(phases.columns->phaseScale == traced.visual().getPhaseScaleFactor());
            requireNoDomainCopies(copies);
        }
    }
}

TEST_CASE("Spectrogram partial refreshes preserve C1 stage costs and effects reuse prepared upstream samples",
          "[cycle][spectrogram-source][complexity]") {
    Fixture f;
    f.load();
    const auto initial = f.graphics->prepare(width);
    REQUIRE(initial.status == Status::Ready);
    const auto frozen = initial.columns->samples;
    const auto fills = f.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto before = f.graphics->counts();
    auto& oscillator = f.repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
    const double gain = oscillator.commandValue(CycleOscillatorDocument::Volume) < 0.5 ? 0.85 : 0.15;
    REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, gain));
    const auto effects = f.graphics->prepare(width, Refresh::Effects);
    REQUIRE(effects.status == Status::Ready);
    REQUIRE(effects.columns->samples != frozen);
    REQUIRE(initial.columns->samples == frozen);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 1, 1, 2 });

    REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, gain == 0.85 ? 0.15 : 0.85));
    REQUIRE(f.graphics->prepare(width, Refresh::Oscillator).status == Status::Ready);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 2, 2, 3 });
    const auto beforeUnison = f.graphics->publication().columns;
    auto& unison = f.engine.audioSource().getUnison();
    unison.setMode(true);
    unison.setEnabled(true);
    REQUIRE(unison.setParameter(Unison::Order, 1.0, 0));
    REQUIRE(unison.setParameter(Unison::Width, 0.83, 0));
    REQUIRE(unison.getOrder(false) > 1);
    REQUIRE(f.graphics->prepare(width, Refresh::Unison).status == Status::Ready);
    REQUIRE(f.graphics->publication().columns->samples != beforeUnison->samples);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 2, 3, 3, 4 });
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
    requireNoDomainCopies(copies);

    const auto retained = f.graphics->publication().columns;
    f.graphics.reset();
    f.visual().destroyArrays();
    REQUIRE_FALSE(retained->samples.empty());
    REQUIRE(retained->records.back().offset < retained->samples.size());
    REQUIRE(initial.columns->samples == frozen);
}

TEST_CASE("Spectrogram effects admission and work do not traverse unrelated source geometry",
          "[cycle][spectrogram-source][complexity]") {
    std::array<std::uint64_t, 2> visits {};
    for (int size = 0; size < 2; ++size) {
        Fixture f;
        f.load();
        REQUIRE(f.graphics->prepare(width).status == Status::Ready);
        for (int index = 0; index < size * 64; ++index) {
            REQUIRE(f.library().addLayer(LayerGroups::GroupTime));
            auto& layer = f.library().getLayerGroup(LayerGroups::GroupTime).layers.back();
            layer.props->active = false;
            auto* cube = new VertCube(layer.mesh);
            cube->guideCurveChans[Vertex::Amp] = 127;
            layer.mesh->addCube(cube);
        }
        const auto before = f.graphics->counts();
        const auto copies = MeshOperationDiagnostics::counts();
        REQUIRE(f.graphics->prepare(width, Refresh::Effects).status == Status::Ready);
        visits[static_cast<std::size_t>(size)] = f.graphics->counts().dependencyMeshes - before.dependencyMeshes;
        REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
        REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
        REQUIRE(f.graphics->counts().stages[VisualDsp::FFTStage] == before.stages[VisualDsp::FFTStage]);
        requireNoDomainCopies(copies);
    }
    REQUIRE(visits[0] == visits[1]);
}

TEST_CASE("Spectrogram rejects unavailable participating guides and DrawWave before numerical rendering",
          "[cycle][spectrogram-source][admission]") {
    Fixture f;
    f.load();
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    const auto before = f.graphics->counts();
    const auto fills = f.engine.guideRuntime().preparationCount();
    auto* mesh = f.library().getCurrentEnvMesh(LayerGroups::GroupPitch);
    REQUIRE_FALSE(mesh->getCubes().empty());
    auto& channel = mesh->getCubes().front()->guideCurveChans[Vertex::Amp];
    const auto original = channel;
    channel = 127;
    const auto unavailable = f.graphics->prepare(width);
    REQUIRE(unavailable.status == Status::GuidesUnavailable);
    REQUIRE(unavailable.columns == nullptr);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    channel = original;
    REQUIRE(f.graphics->prepare(width, Refresh::Effects).status == Status::Ready);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids + 1);

    f.settings().getGlobalSetting(AppSettings::DrawWave) = 1;
    const auto stages = f.graphics->counts().stages;
    REQUIRE(f.graphics->prepare(width).status == Status::UnsupportedDrawWave);
    REQUIRE(f.graphics->publication().columns == nullptr);
    REQUIRE(f.graphics->publication().timeColumns == nullptr);
    REQUIRE(f.graphics->counts().stages == stages);
    REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
}

TEST_CASE("Spectrogram empty and incompatible grids never publish stale prepared columns",
          "[cycle][spectrogram-source][admission]") {
    Fixture f;
    REQUIRE(f.graphics->prepare(width).status == Status::Empty);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> {});
    f.load();
    REQUIRE(f.graphics->prepare(width, Refresh::Effects).status == Status::Ready);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 1, 1, 1 });
    REQUIRE(f.graphics->prepare(0).status == Status::Empty);
    REQUIRE(f.graphics->publication().columns == nullptr);
    REQUIRE(f.graphics->prepare(width + 2, Refresh::Effects).status == Status::Ready);
    REQUIRE(f.graphics->publication().columns->records.size() == width + 2);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 2, 2, 2, 2 });
    f.library().getCurrentLayer(LayerGroups::GroupTime).availability = MeshLibrary::Availability::Quarantined;
    REQUIRE(f.graphics->prepare(width).status == Status::SourceUnavailable);
    REQUIRE(f.graphics->publication().columns == nullptr);
}

TEST_CASE("Spectrogram stage gates retain the original no-op costs before envelopes and effects",
          "[cycle][spectrogram-source][complexity]") {
    Fixture f;
    f.load();
    f.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
    const auto initial = f.graphics->prepare(width);
    REQUIRE(initial.status == Status::Ready);
    REQUIRE(initial.columns->stage == ViewStages::PreProcessing);
    const auto before = f.graphics->counts();
    REQUIRE(before.stages == std::array<std::uint64_t, 4> { 1, 0, 1, 0 });
    REQUIRE(f.graphics->prepare(width, Refresh::Effects).columns == initial.columns);
    REQUIRE(f.graphics->prepare(width, Refresh::Oscillator).columns == initial.columns);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().dependencyMeshes == before.dependencyMeshes);
    REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples);
    REQUIRE(f.graphics->counts().publications == before.publications);
}

TEST_CASE("Volume and Pitch edits prepare only their envelope and reuse certified Time geometry",
          "[cycle][spectrogram-envelope][parity][complexity]") {
    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch }) {
        for (int unrelated : { 0, 64 }) {
            DYNAMIC_SECTION("group=" << group << " unrelated Time layers=" << unrelated) {
                Fixture f;
                Fixture traced;
                f.load();
                traced.load();
                f.library().getCurrentEnvProps(group)->active = true;
                traced.library().getCurrentEnvProps(group)->active = true;
                REQUIRE(f.graphics->prepare(width).status == Status::Ready);
                traced.prepareC1Trace();
                addUnrelatedTimeLayers(f, unrelated);
                const auto before = f.graphics->counts();
                const auto fills = f.engine.guideRuntime().preparationCount();
                const auto copies = MeshOperationDiagnostics::counts();
                for (int update = 1; update <= 2; ++update) {
                    for (auto* target : { &f, &traced }) {
                        target->library().getCurrentEnvProps(group)->scale = update + 1;
                        for (auto* vertex : target->library().getCurrentEnvMesh(group)->getVerts()) {
                            vertex->values[Vertex::Amp] = update == 1 ? 0.6f : 0.4f;
                        }
                    }
                    prepareC1EnvelopeTrace(traced, group);
                    const auto publication = f.graphics->prepareEnvelope(width, group);
                    REQUIRE(publication.status == Status::Ready);
                    requireProduct(*publication.columns, traced.visual().getFreqColumns());
                    const auto& counts = f.graphics->counts();
                    REQUIRE(counts.envelopeGrids == before.envelopeGrids);
                    REQUIRE(counts.oscillatorValidations == before.oscillatorValidations);
                    REQUIRE(counts.dependencyMeshes == before.dependencyMeshes + update);
                    REQUIRE(counts.scratchDependencyQueries == before.scratchDependencyQueries);
                    for (int envelope : envelopeGroups) {
                        REQUIRE(counts.envelopes[envelope] == before.envelopes[envelope] + (envelope == group ? update : 0));
                    }
                    REQUIRE(counts.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
                    for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
                        REQUIRE(counts.stages[stage] == before.stages[stage] + update);
                    }
                }
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
                requireNoDomainCopies(copies);
            }
        }
    }
}

TEST_CASE("Scratch graphic refresh follows the stored affected-source index without unrelated Time work",
          "[cycle][spectrogram-envelope][scratch][complexity]") {
    for (int affected : std::array<int, 4> { CommonEnums::Null, LayerGroups::GroupSpect,
                                          LayerGroups::GroupPhase, LayerGroups::GroupTime }) {
        for (int unrelated : { 0, 64 }) {
            DYNAMIC_SECTION("affected group=" << affected << " unrelated Time layers=" << unrelated) {
                Fixture f;
                f.load();
                setScratchRoutes(f, affected);
                REQUIRE(f.graphics->prepare(width).status == Status::Ready);
                addUnrelatedTimeLayers(f, unrelated);
                const auto initial = f.graphics->publication().columns;
                const auto before = f.graphics->counts();
                const auto fills = f.engine.guideRuntime().preparationCount();
                const auto copies = MeshOperationDiagnostics::counts();
                const auto scratchBefore = f.visual().getScratchContext(0).gridBuffer;
                const std::vector<float> original(scratchBefore.get(), scratchBefore.get() + scratchBefore.size());
                for (int update = 1; update <= 2; ++update) {
                    for (auto* vertex : f.library().getCurrentEnvMesh(LayerGroups::GroupScratch)->getVerts()) {
                        vertex->values[Vertex::Amp] = update == 1 ? 0.3f : 0.7f;
                    }
                    const auto publication = f.graphics->prepareEnvelope(width, LayerGroups::GroupScratch);
                    REQUIRE(publication.status == Status::Ready);
                    const auto& counts = f.graphics->counts();
                    REQUIRE(counts.envelopeGrids == before.envelopeGrids);
                    REQUIRE(counts.envelopes[LayerGroups::GroupScratch] == before.envelopes[LayerGroups::GroupScratch] + update);
                    REQUIRE(counts.envelopes[LayerGroups::GroupVolume] == before.envelopes[LayerGroups::GroupVolume]);
                    REQUIRE(counts.envelopes[LayerGroups::GroupPitch] == before.envelopes[LayerGroups::GroupPitch]);
                    REQUIRE(counts.oscillatorValidations == before.oscillatorValidations);
                    REQUIRE(counts.scratchDependencyQueries == before.scratchDependencyQueries + update);
                    REQUIRE(counts.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]
                            + (affected == LayerGroups::GroupTime ? update : 0));
                    for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
                        REQUIRE(counts.stages[stage] == before.stages[stage] + (affected != CommonEnums::Null ? update : 0));
                    }
                    if (affected == CommonEnums::Null) {
                        REQUIRE(publication.columns == initial);
                        REQUIRE(counts.copiedSamples == before.copiedSamples);
                    }
                }
                const auto scratchAfter = f.visual().getScratchContext(0).gridBuffer;
                REQUIRE_FALSE(std::equal(original.begin(), original.end(), scratchAfter.get()));
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
                requireNoDomainCopies(copies);
            }
        }
    }
}

TEST_CASE("Editing an unrouted Scratch channel does not rebuild Time routed to another channel",
          "[cycle][spectrogram-envelope][scratch][selection][complexity]") {
    Fixture f;
    f.load();
    f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupScratch;
    setScratchRoutes(f, LayerGroups::GroupTime);
    EnvelopeEditorState editor(f.repo());
    {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        REQUIRE(editor.addLayer());
        REQUIRE(editor.selectLayer(1));
    }
    f.library().getCurrentEnvProps(LayerGroups::GroupScratch)->active = true;
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    const auto initial = f.graphics->publication().columns;
    const auto before = f.graphics->counts();
    for (auto* vertex : f.library().getCurrentEnvMesh(LayerGroups::GroupScratch)->getVerts()) {
        vertex->values[Vertex::Amp] = 0.35f;
    }
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupScratch).columns == initial);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples);
    {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        REQUIRE(editor.selectLayer(0));
    }
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupScratch).status == Status::Ready);
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(f.graphics->counts().stages[stage] == before.stages[stage] + 1);
    }
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    REQUIRE(f.graphics->counts().scratchDependencyQueries == before.scratchDependencyQueries + 2);
}

TEST_CASE("Captured Scratch refreshes merge their routed stages after the displayed channel and role change",
          "[cycle][spectrogram-envelope][scratch][captured-binding][complexity]") {
    Fixture f;
    f.load();
    f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupScratch;
    EnvelopeEditorState editor(f.repo());
    {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        while (editor.layerCount() < 3) {
            REQUIRE(editor.addLayer());
        }
        REQUIRE(editor.selectLayer(2));
    }
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
        for (auto& layer : f.library().getLayerGroup(group).layers) {
            layer.props->scratchChan = group == LayerGroups::GroupTime ? 0
                    : group == LayerGroups::GroupSpect ? 1 : CommonEnums::Null;
        }
    }
    for (int channel : { 0, 1, 2 }) {
        f.library().getEnvProps(LayerGroups::GroupScratch, channel)->active = true;
    }
    f.library().rebuildLayerDependencies(LayerGroups::GroupScratch);
    const auto selected = f.library().currentLayerTarget(LayerGroups::GroupScratch);
    const auto time = f.library().layerTarget(selected, 0);
    const auto spectrum = f.library().layerTarget(selected, 1);
    REQUIRE(f.library().getMeshTypesAffectedByLayer(time.group, time.layer).contains(LayerGroups::GroupTime));
    REQUIRE(f.library().getMeshTypesAffectedByLayer(spectrum.group, spectrum.layer).contains(LayerGroups::GroupSpect));
    REQUIRE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupScratch).isEmpty());
    f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupVolume;
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    const auto initial = f.graphics->publication();
    const auto scratch = f.visual().getScratchContext(0).gridBuffer;
    const std::vector<float> previous(scratch.get(), scratch.get() + scratch.size());
    for (auto* vertex : f.library().getEnvMesh(time.group, time.layer)->getVerts()) {
        vertex->values[Vertex::Amp] = 0.35f;
    }
    for (auto* vertex : f.library().getEnvMesh(spectrum.group, spectrum.layer)->getVerts()) {
        vertex->values[Vertex::Amp] = 0.65f;
    }
    const auto before = f.graphics->counts();
    const auto dependencies = f.library().dependencyRebuildCount();
    Source::Request merged;
    merged.addEnvelope(time);
    merged.addEnvelope(spectrum);
    merged.addEnvelope(time);
    merged.add(Refresh::Effects);
    REQUIRE_FALSE(merged.empty());
    REQUIRE(merged.changesScratchInputs());
    const auto publication = f.graphics->prepare(width, merged);
    REQUIRE(publication.status == Status::Ready);
    REQUIRE(publication.columns != initial.columns);
    REQUIRE(publication.timeColumns != initial.timeColumns);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    REQUIRE(f.graphics->counts().envelopes[LayerGroups::GroupScratch] == before.envelopes[LayerGroups::GroupScratch] + 1);
    REQUIRE(f.graphics->counts().envelopes[LayerGroups::GroupVolume] == before.envelopes[LayerGroups::GroupVolume]);
    REQUIRE(f.graphics->counts().scratchDependencyQueries == before.scratchDependencyQueries + 2);
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(f.graphics->counts().stages[stage] == before.stages[stage] + 1);
    }
    const auto changed = f.visual().getScratchContext(0).gridBuffer;
    REQUIRE_FALSE(std::equal(previous.begin(), previous.end(), changed.get()));
    REQUIRE(f.library().getCurrentIndex(LayerGroups::GroupScratch) == selected.layer);
    REQUIRE(f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) == LayerGroups::GroupVolume);
    REQUIRE(f.library().dependencyRebuildCount() == dependencies);

    // Retire the queued Time-channel identity, retaining the independently
    // captured spectral channel. Its current replacement cannot widen the plan.
    Source::Request retiredAndLive;
    retiredAndLive.addEnvelope(time);
    retiredAndLive.addEnvelope(spectrum);
    f.library().setCurrentIndex(LayerGroups::GroupScratch, time.layer);
    const auto replacement = f.library().stampCurrentMesh(time);
    REQUIRE(f.library().isLayerTarget(replacement));
    REQUIRE_FALSE(f.library().isLayerTarget(time));
    f.library().setCurrentIndex(LayerGroups::GroupScratch, selected.layer);
    const auto replay = f.graphics->counts();
    REQUIRE(f.graphics->prepare(width, retiredAndLive).status == Status::Ready);
    REQUIRE(f.graphics->counts().scratchDependencyQueries == replay.scratchDependencyQueries + 1);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == replay.stages[VisualDsp::TimeStage]);
    for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
        REQUIRE(f.graphics->counts().stages[stage] == replay.stages[stage] + 1);
    }
    Source::Request retired;
    retired.addEnvelope(time);
    const auto settled = f.graphics->publication();
    const auto noWork = f.graphics->counts();
    REQUIRE(f.graphics->prepare(width, retired).columns == settled.columns);
    REQUIRE(f.graphics->publication().timeColumns == settled.timeColumns);
    requireNoPreparation(noWork, f.graphics->counts());
}

TEST_CASE("Captured Envelope refreshes retain their role and reject retired storage beside live effects",
          "[cycle][spectrogram-envelope][captured-binding][target-lifetime]") {
    Fixture f;
    f.load();
    const auto volume = f.library().currentLayerTarget(LayerGroups::GroupVolume);
    f.library().getCurrentEnvProps(volume.group)->active = true;
    f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupPitch;
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    const auto before = f.graphics->counts();
    Source::Request request;
    request.addEnvelope(volume);
    REQUIRE_FALSE(request.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, request).status == Status::Ready);
    REQUIRE(f.graphics->counts().envelopes[volume.group] == before.envelopes[volume.group] + 1);
    REQUIRE(f.graphics->counts().envelopes[LayerGroups::GroupPitch] == before.envelopes[LayerGroups::GroupPitch]);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
    for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
        REQUIRE(f.graphics->counts().stages[stage] == before.stages[stage] + 1);
    }
    const auto replacement = f.library().stampCurrentMesh(volume);
    REQUIRE(f.library().isLayerTarget(replacement));
    REQUIRE_FALSE(f.library().isLayerTarget(volume));
    request.add(Refresh::Effects);
    const auto retired = f.graphics->counts();
    REQUIRE(f.graphics->prepare(width, request).status == Status::Ready);
    REQUIRE(f.graphics->counts().envelopes == retired.envelopes);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == retired.stages[VisualDsp::TimeStage]);
    REQUIRE(f.graphics->counts().stages[VisualDsp::EnvStage] == retired.stages[VisualDsp::EnvStage]);
    REQUIRE(f.graphics->counts().stages[VisualDsp::FFTStage] == retired.stages[VisualDsp::FFTStage]);
    REQUIRE(f.graphics->counts().stages[VisualDsp::FXStage] == retired.stages[VisualDsp::FXStage] + 1);
    REQUIRE(f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) == LayerGroups::GroupPitch);
}

TEST_CASE("Incremental envelopes retain full-preparation admission and reject unavailable edited guides before work",
          "[cycle][spectrogram-envelope][admission]") {
    Fixture f;
    f.load();
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupPitch).status == Status::Ready);
    REQUIRE(f.graphics->counts().envelopeGrids == 1);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 1, 1, 1 });
    const auto before = f.graphics->counts();
    auto* mesh = f.library().getCurrentEnvMesh(LayerGroups::GroupPitch);
    REQUIRE_FALSE(mesh->getCubes().empty());
    mesh->getCubes().front()->guideCurveChans[Vertex::Amp] = 127;
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupPitch).status == Status::GuidesUnavailable);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().envelopes == before.envelopes);
    REQUIRE(f.graphics->counts().oscillatorValidations == before.oscillatorValidations);
    f.settings().getGlobalSetting(AppSettings::DrawWave) = 1;
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupPitch).status == Status::UnsupportedDrawWave);
    REQUIRE(f.graphics->publication().columns == nullptr);
}

TEST_CASE("Raw library restoration builds Scratch dependencies silently and layerChanged keeps its notifying boundary",
          "[cycle][spectrogram-envelope][scratch][restoration]") {
    for (bool xml : { false, true }) {
        DYNAMIC_SECTION("XML=" << xml) {
            Fixture f;
            f.load();
            setScratchRoutes(f, LayerGroups::GroupTime);
            const auto json = f.library().writeJSON();
            juce::XmlElement encoded("Preset");
            f.library().writeXML(&encoded);
            struct Observer : MeshLibrary::Listener {
                explicit Observer(MeshLibrary& library) : library(library) {}
                void layerGroupAdded(int) override { ++added; }
                void effectiveMeshChanged(int, Mesh*) override { ++effective; }
                void layerChanged(int group, int) override {
                    ++changed;
                    REQUIRE(library.getMeshTypesAffectedByCurrent(group).contains(LayerGroups::GroupTime));
                }
                MeshLibrary& library;
                int added {};
                int effective {};
                int changed {};
            } observer(f.library());
            const auto subscription = f.library().subscribe(observer);
            REQUIRE((xml ? f.library().readXML(&encoded) : f.library().readJSON(json)));
            REQUIRE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupScratch).contains(LayerGroups::GroupTime));
            REQUIRE(observer.changed == 0);
            REQUIRE(observer.added == f.library().getNumGroups());
            REQUIRE(observer.effective == f.library().getNumGroups());
            for (auto& layer : f.library().getLayerGroup(LayerGroups::GroupTime).layers) {
                layer.props->scratchChan = CommonEnums::Null;
            }
            f.library().rebuildLayerDependencies(LayerGroups::GroupScratch);
            REQUIRE_FALSE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupScratch).contains(LayerGroups::GroupTime));
            REQUIRE(observer.changed == 0);
            f.library().getCurrentProps(LayerGroups::GroupTime)->scratchChan = 0;
            f.library().layerChanged(LayerGroups::GroupScratch, -1);
            REQUIRE(observer.changed == 1);
            REQUIRE(observer.added == f.library().getNumGroups());
            REQUIRE(observer.effective == f.library().getNumGroups());
        }
    }
}

TEST_CASE("Scratch membership preserves the semantic owner's incremental versus SourceMorph decision",
          "[cycle][spectrogram-envelope][scratch][membership]") {
    Fixture f;
    f.load();
    f.settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupScratch;
    setScratchRoutes(f, LayerGroups::GroupSpect);
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    EnvelopeEditorState editor(f.repo());
    EnvelopeEditorState::Result added;
    {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        added = editor.addLayer();
    }
    REQUIRE(added);
    REQUIRE_FALSE(added.globalRefresh);
    REQUIRE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupScratch).contains(LayerGroups::GroupSpect));
    const auto before = f.graphics->counts();
    REQUIRE(f.graphics->prepareEnvelope(width, LayerGroups::GroupScratch).status == Status::Ready);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
    EnvelopeEditorState::Result removed;
    {
        const juce::ScopedLock audio(f.engine.audioSource().getLock());
        removed = editor.removeLayer();
    }
    REQUIRE(removed);
    REQUIRE(removed.globalRefresh);
    // C1's explicit SourceMorph branch is not recoverable from the post-removal route index.
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage] + 1);
    REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids + 1);
}

TEST_CASE("Original morph policy selects prepared primary-axis columns and invalidates only relevant grid motion",
          "[cycle][spectrogram-source][morph][complexity]") {
    Fixture f;
    f.load();
    const auto initial = f.graphics->prepare(width);
    REQUIRE(initial.status == Status::Ready);
    const auto before = f.graphics->counts();
    const auto copies = MeshOperationDiagnostics::counts();
    for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes, ViewStages::PostSpectrum, ViewStages::PostFX }) {
        for (int primary : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
                REQUIRE(CycleMorphDocument::requiresGraphicGridRefresh(dimension, primary, stage) == (dimension != primary));
            }
            REQUIRE(CycleMorphDocument::requiresGraphicGridRefresh(CycleMorphDocument::panDimension, primary, stage)
                    == (stage >= ViewStages::PostEnvelopes));
        }
    }
    REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, 0.37));
    REQUIRE_FALSE(CycleMorphDocument::requiresGraphicGridRefresh(Vertex::Time,
            f.engine.morphDocument().getPrimaryDimension(), ViewStages::PostFX));
    REQUIRE(f.graphics->publication().columns == initial.columns);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples);
    REQUIRE(f.graphics->counts().dependencyMeshes == before.dependencyMeshes);
    requireNoDomainCopies(copies);
}

TEST_CASE("One graphic preparation publishes exact selected-stage Time and frequency rows together",
          "[cycle][graphic-products][time][parity]") {
    for (int axis : { Vertex::Time, Vertex::Red }) {
        DYNAMIC_SECTION("primary axis=" << axis) {
            Fixture f;
            f.load("SimpleBass");
            f.engine.morphDocument().setPrimaryDimension(axis);
            for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes,
                               ViewStages::PostSpectrum, ViewStages::PostFX }) {
                CAPTURE(stage);
                f.settings().getGlobalSetting(AppSettings::ViewStage) = stage;
                const auto before = f.graphics->counts();
                const auto fills = f.engine.guideRuntime().preparationCount();
                const auto copies = MeshOperationDiagnostics::counts();
                const auto publication = f.graphics->prepare(width);
                REQUIRE(publication.status == Status::Ready);
                REQUIRE(publication.timeColumns != nullptr);
                REQUIRE(publication.columns->stage == stage);
                REQUIRE(publication.timeColumns->stage == stage);
                requireProduct(*publication.columns, f.visual().getFreqColumns());
                requireProduct(*publication.timeColumns, f.visual().getTimeColumns());
                const auto packed = f.visual().getTimeArray();
                REQUIRE(publication.timeColumns->samples.size() == static_cast<std::size_t>(packed.size()));
                const Buffer<float> retained(const_cast<float*>(publication.timeColumns->samples.data()), packed.size());
                REQUIRE(retained.normDiffL2(packed) == 0.f);
                REQUIRE(publication.timeColumns->detailReduced == f.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
                if (axis == Vertex::Red) {
                    const auto& records = publication.timeColumns->records;
                    REQUIRE(records.front().count > records.back().count);
                    REQUIRE(records.front().midiKey < records.back().midiKey);
                }
                const auto& after = f.graphics->counts();
                REQUIRE(after.publications == before.publications + 1);
                REQUIRE(after.copiedSamples == before.copiedSamples + publication.columns->samples.size());
                REQUIRE(after.timeCopiedSamples == before.timeCopiedSamples + publication.timeColumns->samples.size());
                REQUIRE(after.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage] + 1);
                REQUIRE(after.stages[VisualDsp::EnvStage] == before.stages[VisualDsp::EnvStage] + (stage >= ViewStages::PostEnvelopes));
                REQUIRE(after.stages[VisualDsp::FFTStage] == before.stages[VisualDsp::FFTStage] + 1);
                REQUIRE(after.stages[VisualDsp::FXStage] == before.stages[VisualDsp::FXStage] + (stage >= ViewStages::PostFX));
                REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
                requireNoDomainCopies(copies);
            }
        }
    }
}

TEST_CASE("Owning Time publications retain C1 partial costs and survive no-op batches and engine teardown",
          "[cycle][graphic-products][time][ownership][complexity]") {
    std::shared_ptr<const Source::TimeColumns> retained;
    std::vector<float> frozen;
    {
        Fixture f;
        f.load();
        const auto initial = f.graphics->prepare(width);
        const auto before = f.graphics->counts();
        const auto initialSamples = initial.timeColumns->samples;
        const auto fills = f.engine.guideRuntime().preparationCount();
        const auto copies = MeshOperationDiagnostics::counts();
        auto& oscillator = f.repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
        const double gain = oscillator.commandValue(CycleOscillatorDocument::Volume) < 0.5 ? 0.85 : 0.15;
        REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, gain));
        f.repo().get<TimeRasterizer>("TimeRasterizer").preUpdateHook(ReduceDetail);
        const auto effects = f.graphics->prepare(width, Refresh::Effects);
        REQUIRE(effects.status == Status::Ready);
        REQUIRE(effects.timeColumns != initial.timeColumns);
        REQUIRE(effects.timeColumns->detailReduced);
        REQUIRE(effects.timeColumns->samples != initialSamples);
        requireProduct(*effects.timeColumns, f.visual().getTimeColumns());
        REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> { 1, 1, 1, 2 });
        REQUIRE(f.graphics->counts().envelopeGrids == before.envelopeGrids);
        const auto after = f.graphics->counts();
        for (double position : { 0.2, 0.8 }) {
            REQUIRE(f.engine.morphDocument().setValue(Vertex::Time, position));
            const auto publication = f.graphics->prepare(width, Source::Request {});
            REQUIRE(publication.timeColumns == effects.timeColumns);
            REQUIRE(publication.columns == effects.columns);
            REQUIRE(f.graphics->counts().timeCopiedSamples == after.timeCopiedSamples);
            REQUIRE(f.graphics->counts().copiedSamples == after.copiedSamples);
            REQUIRE(f.graphics->counts().stages == after.stages);
        }
        REQUIRE(f.engine.guideRuntime().preparationCount() == fills);
        REQUIRE(initial.timeColumns->samples == initialSamples);
        requireNoDomainCopies(copies);
        retained = effects.timeColumns;
        frozen = retained->samples;
        f.graphics.reset();
        f.visual().destroyArrays();
        REQUIRE(retained->samples == frozen);
    }
    REQUIRE_FALSE(frozen.empty());
    REQUIRE(retained->samples == frozen);
}

TEST_CASE("Selected-stage Time products retain independent original C1 sample and record bits",
          "[cycle][graphic-products][time][frozen-c1]") {
    const char* reference = std::getenv("AMARANTH_GRAPHIC_TIME_C1_FRAME");
    if (reference == nullptr) {
        SKIP("Supply the independent selected-stage C1 Time evidence directory");
    }
    struct Case {
        const char* preset;
        int axis;
        const char* axisName;
    };
    const std::array<Case, 3> cases {{
        { "SimpleBass", Vertex::Time, "Time" },
        { "SimpleBass", Vertex::Red, "Red" },
        { "Cello", Vertex::Time, "Time" }
    }};
    const std::array<const char*, 4> stages { "Pre", "Env", "Spectrum", "FX" };
    for (const auto& fixture : cases) {
        DYNAMIC_SECTION(fixture.preset << " axis=" << fixture.axisName) {
            Fixture f;
            f.load(fixture.preset);
            f.engine.morphDocument().setPrimaryDimension(fixture.axis);
            const auto directory = juce::File(juce::String::fromUTF8(reference))
                    .getChildFile(juce::String(fixture.preset) + "-" + fixture.axisName);
            for (int stage = ViewStages::PreProcessing; stage <= ViewStages::PostFX; ++stage) {
                CAPTURE(stage);
                f.settings().getGlobalSetting(AppSettings::ViewStage) = stage;
                const auto publication = f.graphics->prepare(493);
                REQUIRE(publication.status == Status::Ready);
                const auto& time = *publication.timeColumns;
                juce::MemoryBlock samples;
                const auto prefix = juce::String("c1-") + stages[static_cast<std::size_t>(stage)];
                REQUIRE(directory.getChildFile(prefix + "-samples.f32").loadFileAsData(samples));
                REQUIRE(samples.getSize() == time.samples.size() * sizeof(float));
                REQUIRE(std::memcmp(samples.getData(), time.samples.data(), samples.getSize()) == 0);
                juce::MemoryBlock records;
                REQUIRE(directory.getChildFile(prefix + "-records.bin").loadFileAsData(records));
                REQUIRE(records.getSize() == time.records.size() * 20);
                const auto* bytes = static_cast<const char*>(records.getData());
                for (const auto& record : time.records) {
                    std::uint64_t offset;
                    std::int32_t count;
                    float x;
                    std::int32_t key;
                    std::memcpy(&offset, bytes, 8);
                    std::memcpy(&count, bytes + 8, 4);
                    std::memcpy(&x, bytes + 12, 4);
                    std::memcpy(&key, bytes + 16, 4);
                    REQUIRE(record.offset == offset);
                    REQUIRE(record.count == count);
                    REQUIRE(std::memcmp(&record.x, &x, sizeof(float)) == 0);
                    REQUIRE(record.midiKey == key);
                    bytes += 20;
                }
            }
        }
    }
}

TEST_CASE("Display-only spectral selection lazily captures C1 matrices without Time or preparation work",
          "[cycle][graphic-products][spectrum-domain][complexity][parity]") {
    for (int axis : { Vertex::Time, Vertex::Red }) {
        DYNAMIC_SECTION("primary axis=" << axis) {
            Fixture f;
            f.load("SimpleBass");
            f.engine.morphDocument().setPrimaryDimension(axis);
            const auto initial = f.graphics->prepare(width);
            REQUIRE(initial.status == Status::Ready);
            const auto before = f.graphics->counts();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto guides = f.engine.guideRuntime().preparationCount();
            SpectrumGraphicSource selected(f.repo());
            Source::Request request;
            request.selectDisplayMode();
            REQUIRE_FALSE(request.empty());

            REQUIRE(selected.selectDisplayMode(false));
            const auto phase = f.graphics->prepare(width, request);
            REQUIRE(phase.status == Status::Ready);
            REQUIRE_FALSE(phase.columns->magnitude);
            REQUIRE(phase.columns->phaseScale == f.visual().getPhaseScaleFactor());
            REQUIRE(phase.timeColumns == initial.timeColumns);
            requireProduct(*phase.columns, f.visual().getFreqColumns());
            requireNoPreparation(before, f.graphics->counts());
            REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples + phase.columns->samples.size());
            REQUIRE(f.graphics->counts().publications == before.publications + 1);

            const auto captured = f.graphics->counts();
            for (bool magnitude : { true, false, true }) {
                REQUIRE(selected.selectDisplayMode(magnitude));
                const auto next = f.graphics->prepare(width + 1, request);
                REQUIRE(next.columns == (magnitude ? initial.columns : phase.columns));
                REQUIRE(next.timeColumns == initial.timeColumns);
                requireProduct(*next.columns, f.visual().getFreqColumns());
                REQUIRE(f.graphics->counts().copiedSamples == captured.copiedSamples);
                requireNoPreparation(before, f.graphics->counts());
            }
            const auto published = f.graphics->counts().publications;
            REQUIRE(f.graphics->prepare(width, request).columns == initial.columns);
            REQUIRE(f.graphics->counts().publications == published);
            REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
            requireNoDomainCopies(copies);
        }
    }
}

TEST_CASE("Real effects preparation invalidates lazy spectral alternatives before the next domain switch",
          "[cycle][graphic-products][spectrum-domain][effects][cache]") {
    Fixture f;
    f.load();
    const auto initial = f.graphics->prepare(width);
    REQUIRE(initial.status == Status::Ready);
    SpectrumGraphicSource selected(f.repo());
    Source::Request display;
    display.selectDisplayMode();
    REQUIRE(selected.selectDisplayMode(false));
    const auto phase = f.graphics->prepare(width, display);
    const auto frozenPhase = phase.columns->samples;
    REQUIRE(selected.selectDisplayMode(true));
    REQUIRE(f.graphics->prepare(width, display).columns == initial.columns);

    auto& oscillator = f.repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
    REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume,
            oscillator.commandValue(CycleOscillatorDocument::Volume) < 0.5 ? 0.85 : 0.15));
    const auto effects = f.graphics->prepare(width, Refresh::Effects);
    REQUIRE(effects.timeColumns != initial.timeColumns);
    const auto before = f.graphics->counts();
    REQUIRE(selected.selectDisplayMode(false));
    const auto newPhase = f.graphics->prepare(width, display);
    REQUIRE(newPhase.columns != phase.columns);
    REQUIRE(newPhase.timeColumns == effects.timeColumns);
    requireProduct(*newPhase.columns, f.visual().getFreqColumns());
    requireNoPreparation(before, f.graphics->counts());
    REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples + newPhase.columns->samples.size());
    REQUIRE(phase.columns->samples == frozenPhase);

    REQUIRE(selected.selectDisplayMode(true));
    REQUIRE(f.graphics->prepare(width, display).columns == effects.columns);
    REQUIRE(selected.selectDisplayMode(false));
    const auto retained = f.graphics->prepare(width, display);
    REQUIRE(retained.columns == newPhase.columns);
    const auto retainedSamples = retained.columns->samples;
    f.visual().destroyArrays();
    REQUIRE(retained.columns->samples == retainedSamples);
    REQUIRE(phase.columns->samples == frozenPhase);
}

TEST_CASE("Merged spectral domain and effects intents capture the completed chain only once",
          "[cycle][graphic-products][spectrum-domain][batch]") {
    Fixture f;
    f.load();
    REQUIRE(f.graphics->prepare(width).status == Status::Ready);
    const auto before = f.graphics->counts();
    SpectrumGraphicSource selected(f.repo());
    REQUIRE(selected.selectDisplayMode(false));
    Source::Request merged;
    merged.selectDisplayMode();
    merged.add(Refresh::Effects);
    const auto publication = f.graphics->prepare(width, merged);
    REQUIRE(publication.status == Status::Ready);
    REQUIRE_FALSE(publication.columns->magnitude);
    requireProduct(*publication.columns, f.visual().getFreqColumns());
    REQUIRE(f.graphics->counts().publications == before.publications + 1);
    REQUIRE(f.graphics->counts().copiedSamples == before.copiedSamples + publication.columns->samples.size());
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
    REQUIRE(f.graphics->counts().stages[VisualDsp::FXStage] == before.stages[VisualDsp::FXStage] + 1);
}

TEST_CASE("Nordic to OctaveLead graphics retain all twelve restored Single Unison voices",
          "[cycle][graphic-products][unison][preset-load-crash]") {
    Fixture f;
    auto& unison = f.engine.audioSource().getUnison();
    constexpr int crashWidth = 641;
    f.load("Nordic 1");
    REQUIRE(unison.isEnabled());
    REQUIRE_FALSE(unison.isGroupMode());
    REQUIRE(unison.getOrder(false) == 5);
    REQUIRE(f.graphics->prepare(crashWidth).status == Status::Ready);

    f.load("OctaveLead");
    REQUIRE(unison.isEnabled());
    REQUIRE_FALSE(unison.isGroupMode());
    REQUIRE(unison.voiceCount() == 12);
    REQUIRE(unison.getOrder(false) == 12);
    REQUIRE(unison.getOrder(false) > CycleDsp::maximumUnisonOrder);
    REQUIRE(f.settings().getGlobalSettingValue(AppSettings::ViewStage) == ViewStages::PostFX);
    const auto before = f.graphics->counts();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = f.engine.guideRuntime().preparationCount();
    const auto publication = f.graphics->prepare(crashWidth);
    REQUIRE(publication.status == Status::Ready);
    REQUIRE(publication.columns != nullptr);
    REQUIRE(publication.timeColumns != nullptr);
    REQUIRE_FALSE(publication.timeColumns->samples.empty());
    requireProduct(*publication.columns, f.visual().getFreqColumns());
    requireProduct(*publication.timeColumns, f.visual().getTimeColumns());
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(f.graphics->counts().stages[std::size_t(stage)] == before.stages[std::size_t(stage)] + 1);
    }
    REQUIRE(unison.getOrder(false) == 12);
    REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
    requireNoDomainCopies(copies);

    // A valid voice beyond Group mode's ten-voice layout contributes to the
    // original mixer. Clamping Single mode to that limit would hide this edit.
    // This headless fixture has no callback to consume the restored audio bank;
    // indexed commands require the original publication on both sides first.
    unison.audioThreadUpdate();
    REQUIRE(unison.getOrder(true) == 12);
    const float lastPhase = float(unison.getPhase(11, false));
    REQUIRE(unison.setParameter(Unison::Phase, lastPhase < 0.5f ? 0.71 : 0.19, 11));
    const auto changed = f.graphics->prepare(crashWidth, Refresh::Unison);
    REQUIRE(changed.status == Status::Ready);
    REQUIRE(changed.timeColumns != nullptr);
    REQUIRE(changed.timeColumns->samples.size() == publication.timeColumns->samples.size());
    const Buffer<float> original(const_cast<float*>(publication.timeColumns->samples.data()),
            int(publication.timeColumns->samples.size()));
    const Buffer<float> actual(const_cast<float*>(changed.timeColumns->samples.data()),
            int(changed.timeColumns->samples.size()));
    REQUIRE(actual.normDiffL2(original) > 0.f);
    requireProduct(*changed.timeColumns, f.visual().getTimeColumns());
    REQUIRE(unison.getOrder(false) == 12);
    REQUIRE(f.engine.guideRuntime().preparationCount() == guides);
    requireNoDomainCopies(copies);
}
