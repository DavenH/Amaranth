#include <array>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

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
#include "../GraphicProductsSource.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VisualDsp.h"
#include "../../Updating/GraphicRefreshPlan.h"
#include "../../Util/CycleEnums.h"

namespace {
    using Source = GraphicProductsSource;
    using Target = GraphicRefreshPlan::Target;
    constexpr int width = 24;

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

        void load(const char* name = "Cello.cyc") {
            const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
            REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
            CyclePresetPreparation(repo()).prepareEffectMeshes();
            settings().getGlobalSetting(AppSettings::DrawWave) = 0;
            settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = 1;
            engine.morphDocument().setPrimaryDimension(Vertex::Time);
        }

        void envelope(int group) {
            if (group != LayerGroups::GroupWavePitch) {
                auto* rasterizer = EnvelopeGraphicSource(repo()).envelopeRasterizer(group);
                rasterizer->setMesh(library().getCurrentEnvMesh(group));
                rasterizer->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
                auto position = engine.morphDocument().getMorphPosition();
                position.resetTime();
                rasterizer->setMorphPosition(position);
                rasterizer->performUpdate(Update);
            }
            visual().rasterizeEnv(group, width);
        }

        void scratch() {
            envelope(LayerGroups::GroupScratch);
            repo().get<TimeRasterizer>("TimeRasterizer").pullModPositionAndAdjust();
            repo().get<SpectRasterizer>("SpectRasterizer").pullModPositionAndAdjust();
            repo().get<PhaseRasterizer>("PhaseRasterizer").pullModPositionAndAdjust();
        }

        void downstream(bool time, int stage = ViewStages::PostFX) {
            const juce::ScopedLock audio(engine.audioSource().getLock());
            const juce::ScopedLock calculation(visual().getCalculationLock());
            const GuideCurveProvider::ScopedAccess access(&engine.guideRuntime());
            if (time) {
                visual().prepareStage(VisualDsp::TimeStage, { width });
            }
            if (stage >= ViewStages::PostEnvelopes) {
                visual().prepareStage(VisualDsp::EnvStage, { width });
            }
            visual().prepareStage(VisualDsp::FFTStage, { width });
            if (stage >= ViewStages::PostFX) {
                visual().prepareStage(VisualDsp::FXStage, { width });
            }
        }

        void clearGuideBindings() {
            for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase,
                               LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
                for (auto& layer : library().getLayerGroup(group).layers) {
                    for (auto* cube : layer.mesh->getCubes()) {
                        for (auto& channel : cube->guideCurveChans) {
                            channel = CommonEnums::Null;
                        }
                    }
                }
            }
        }

        void bindGuide(int group, int layer = 0) {
            auto* mesh = library().getMesh(group, layer);
            REQUIRE_FALSE(mesh->getCubes().empty());
            mesh->getCubes().front()->guideCurveChans[Vertex::Amp] = 0;
        }

        void publishGuide() {
            auto* mesh = library().getCurrentMesh(LayerGroups::GroupGuideCurve);
            for (auto* vertex : mesh->getVerts()) {
                vertex->values[Vertex::Amp] = 0.7f * vertex->values[Vertex::Amp] + 0.1f;
            }
            // The actual guide owner publishes resources before the mutation notification.
            engine.guideRuntime().prepareAllTables();
            library().layerChanged(LayerGroups::GroupGuideCurve, 0);
        }

        ColdBootstrapProof::PrivateHome home;
        juce::ScopedJuceInitialiser_GUI events;
        CycleEngineBootstrap engine;
        std::unique_ptr<Source> graphics;
    };

    void requireColumns(const Source::NumericColumns& actual, const std::vector<Column>& expected) {
        REQUIRE(actual.records.size() == expected.size());
        std::size_t offset = 0;
        for (std::size_t index = 0; index < expected.size(); ++index) {
            const auto& record = actual.records[index];
            REQUIRE(record.offset == offset);
            REQUIRE(record.count == expected[index].size());
            REQUIRE(record.x == expected[index].x);
            REQUIRE(record.midiKey == expected[index].midiKey);
            REQUIRE(std::memcmp(actual.samples.data() + offset, expected[index].get(),
                    static_cast<std::size_t>(record.count) * sizeof(float)) == 0);
            offset += static_cast<std::size_t>(record.count);
        }
        REQUIRE(actual.samples.size() == offset);
    }

    void growUnrelatedTime(Fixture& f, int layers) {
        auto* current = f.library().getCurrentMesh(LayerGroups::GroupTime);
        for (int index = 0; index < layers * 32; ++index) {
            current->addVertex(new Vertex());
        }
        // These references must not be inspected while certified Time buffers are reused.
        current->getCubes().front()->guideCurveChans[Vertex::Amp] = 127;
        for (int index = 0; index < layers; ++index) {
            REQUIRE(f.library().addLayer(LayerGroups::GroupTime));
            f.library().getLayerGroup(LayerGroups::GroupTime).layers.back().props->active = false;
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

TEST_CASE("Shared graphic dependency eligibility preserves original C1 targets and first-seen edge order",
          "[cycle][spectrogram-routing][plan]") {
    const juce::Array<int> affected { LayerGroups::GroupScratch, LayerGroups::GroupPhase,
            LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPitch, LayerGroups::GroupWavePitch };
    for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes, ViewStages::PostSpectrum, ViewStages::PostFX }) {
        const GraphicRefreshPlan plan(affected, stage);
        const std::vector<Target> expected = stage < ViewStages::PostEnvelopes ? std::vector<Target> {}
                : std::vector<Target> { Target::Envelope, Target::Scratch, Target::Spectrum, Target::Time };
        REQUIRE(std::vector<Target>(plan.begin(), plan.end()) == expected);
    }
}

TEST_CASE("Spectrum and oscillator partial admission reuses Time geometry at every applicable stage",
          "[cycle][spectrogram-routing][spectrum][complexity][parity]") {
    for (auto kind : { Source::Refresh::Spectrum, Source::Refresh::Oscillator }) {
        for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes, ViewStages::PostSpectrum, ViewStages::PostFX }) {
            for (int unrelated : { 0, 64 }) {
                DYNAMIC_SECTION("kind=" << int(kind) << " stage=" << stage << " Time growth=" << unrelated) {
                    Fixture actual;
                    Fixture traced;
                    for (auto* f : { &actual, &traced }) {
                        f->load("AcidStab.cyc");
                        f->settings().getGlobalSetting(AppSettings::ViewStage) = stage;
                        REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
                    }
                    const auto initial = actual.graphics->publication().columns;
                    growUnrelatedTime(actual, unrelated);
                    const auto before = actual.graphics->counts();
                    const auto copies = MeshOperationDiagnostics::counts();
                    const auto tables = actual.engine.guideRuntime().preparationCount();
                    for (auto* f : { &actual, &traced }) {
                        if (kind == Source::Refresh::Spectrum) {
                            f->library().getCurrentProps(LayerGroups::GroupSpect)->range = 0.35f;
                        } else {
                            auto& oscillator = f->repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
                            const double gain = oscillator.commandValue(CycleOscillatorDocument::Volume) < 0.5 ? 0.85 : 0.15;
                            REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, gain));
                        }
                    }
                    Source::Request request;
                    request.add(kind);
                    REQUIRE_FALSE(request.changesScratchInputs());
                    const auto result = actual.graphics->prepare(width, request);
                    REQUIRE(result.status == Source::Status::Ready);
                    const auto& after = actual.graphics->counts();
                    REQUIRE(after.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
                    REQUIRE(after.sourceLayerVisits[0] == before.sourceLayerVisits[0]);
                    REQUIRE(after.sourceGeometryValidations[0] == before.sourceGeometryValidations[0]);
                    REQUIRE(after.envelopes == before.envelopes);
                    REQUIRE(after.envelopeGrids == before.envelopeGrids);
                    if (kind == Source::Refresh::Oscillator && stage < ViewStages::PostEnvelopes) {
                        REQUIRE(result.columns == initial);
                        REQUIRE(after.stages == before.stages);
                        REQUIRE(after.dependencyMeshes == before.dependencyMeshes);
                    } else {
                        traced.downstream(false, stage);
                        requireColumns(*result.columns, traced.visual().getFreqColumns());
                        REQUIRE(result.columns != initial);
                        REQUIRE(after.stages[VisualDsp::EnvStage] == before.stages[VisualDsp::EnvStage]
                                + (stage >= ViewStages::PostEnvelopes ? 1 : 0));
                        REQUIRE(after.stages[VisualDsp::FFTStage] == before.stages[VisualDsp::FFTStage] + 1);
                        REQUIRE(after.stages[VisualDsp::FXStage] == before.stages[VisualDsp::FXStage]
                                + (stage >= ViewStages::PostFX ? 1 : 0));
                    }
                    REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
                    requireNoCopies(copies);
                }
            }
        }
    }
}

TEST_CASE("Partial spectral rendering still admits its Spect Phase and Pitch runtime dependencies",
          "[cycle][spectrogram-routing][admission]") {
    for (auto kind : { Source::Refresh::Spectrum, Source::Refresh::Oscillator }) {
        for (int group : { LayerGroups::GroupSpect, LayerGroups::GroupPhase, LayerGroups::GroupPitch }) {
            DYNAMIC_SECTION("kind=" << int(kind) << " unavailable runtime group=" << group) {
                Fixture f;
                f.load();
                REQUIRE(f.graphics->prepare(width).status == Source::Status::Ready);
                auto* mesh = f.library().getCurrentMesh(group);
                REQUIRE_FALSE(mesh->getCubes().empty());
                mesh->getCubes().front()->guideCurveChans[Vertex::Amp] = 127;
                const auto before = f.graphics->counts();
                REQUIRE(f.graphics->prepare(width, kind).status == Source::Status::GuidesUnavailable);
                REQUIRE(f.graphics->publication().columns == nullptr);
                REQUIRE(f.graphics->counts().stages == before.stages);
                REQUIRE(f.graphics->counts().sourceLayerVisits[0] == before.sourceLayerVisits[0]);
            }
        }
    }
}

TEST_CASE("Guide preparation preserves C1 current-envelope and selected Scratch dependency routing",
          "[cycle][spectrogram-routing][guide][parity][complexity]") {
    struct Case {
        std::vector<int> affected;
        int currentEnvelope;
        bool scratchUsesTime;
        bool otherScratch;
    };
    const Case cases[] {
        { { LayerGroups::GroupSpect }, LayerGroups::GroupVolume, false, false },
        { { LayerGroups::GroupTime, LayerGroups::GroupSpect }, LayerGroups::GroupVolume, false, false },
        { { LayerGroups::GroupVolume, LayerGroups::GroupPitch }, LayerGroups::GroupScratch, true, false },
        { { LayerGroups::GroupScratch, LayerGroups::GroupSpect }, LayerGroups::GroupPitch, true, false },
        { { LayerGroups::GroupScratch }, LayerGroups::GroupVolume, false, true },
        { { LayerGroups::GroupScratch }, LayerGroups::GroupScratch, true, false },
        { { LayerGroups::GroupPitch }, LayerGroups::GroupWavePitch, false, false }
    };
    for (std::size_t index = 0; index < std::size(cases); ++index) {
        DYNAMIC_SECTION("C1 guide route=" << index) {
            const auto& test = cases[index];
            Fixture actual;
            Fixture traced;
            for (auto* f : { &actual, &traced }) {
                f->load();
                f->clearGuideBindings();
                f->library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
                f->library().setCurrentIndex(LayerGroups::GroupScratch, 0);
                f->settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = test.currentEnvelope;
                for (int group : test.affected) {
                    f->bindGuide(group, group == LayerGroups::GroupScratch && test.otherScratch ? 1 : 0);
                }
                for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                    for (auto& layer : f->library().getLayerGroup(group).layers) {
                        layer.props->scratchChan = group == LayerGroups::GroupSpect ? 0 : CommonEnums::Null;
                        if (group == LayerGroups::GroupTime) {
                            layer.props->scratchChan = test.scratchUsesTime ? 0 : (test.otherScratch ? 1 : CommonEnums::Null);
                        }
                    }
                }
                f->library().rebuildLayerDependencies(LayerGroups::GroupScratch);
                f->library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
                REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
                f->publishGuide();
            }
            const bool scratch = index >= 3 && index <= 5;
            const bool envelope = index >= 2;
            const bool time = index == 1 || (scratch && test.scratchUsesTime);
            // Explicit original ScratchUpdate -> EnvelopeDelegate -> graph-stage trace;
            // deliberately does not consult the new shared plan for its oracle.
            if (scratch) {
                traced.scratch();
            }
            if (envelope) {
                traced.envelope(test.currentEnvelope);
            }
            traced.downstream(time);
            if (!time) {
                growUnrelatedTime(actual, 64);
            }
            const auto before = actual.graphics->counts();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto tables = actual.engine.guideRuntime().preparationCount();
            Source::Request request;
            request.addGuide();
            REQUIRE(request.changesScratchInputs());
            const auto result = actual.graphics->prepare(width, request);
            REQUIRE(result.status == Source::Status::Ready);
            requireColumns(*result.columns, traced.visual().getFreqColumns());
            const auto& after = actual.graphics->counts();
            REQUIRE(after.guideDependencyQueries == before.guideDependencyQueries + 1);
            REQUIRE(after.scratchDependencyQueries == before.scratchDependencyQueries + (scratch ? 1 : 0));
            REQUIRE(after.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage] + (time ? 1 : 0));
            if (!time) {
                REQUIRE(after.sourceLayerVisits[0] == before.sourceLayerVisits[0]);
                REQUIRE(after.sourceGeometryValidations[0] == before.sourceGeometryValidations[0]);
            }
            for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
                REQUIRE(after.stages[stage] == before.stages[stage] + 1);
            }
            for (int group = LayerGroups::GroupVolume; group <= LayerGroups::GroupScratch; ++group) {
                const int expected = (scratch && group == LayerGroups::GroupScratch ? 1 : 0)
                        + (envelope && group == test.currentEnvelope ? 1 : 0);
                REQUIRE(after.envelopes[static_cast<std::size_t>(group)]
                        == before.envelopes[static_cast<std::size_t>(group)] + expected);
            }
            REQUIRE(after.envelopeGrids == before.envelopeGrids);
            REQUIRE(after.publications == before.publications + 1);
            REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
            requireNoCopies(copies);
        }
    }
}

TEST_CASE("Guide readiness belongs to the actual guide owner and unused guides retain the publication",
          "[cycle][spectrogram-routing][guide][admission]") {
    Fixture f;
    f.load();
    f.clearGuideBindings();
    f.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
    f.library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
    const auto initial = f.graphics->prepare(width);
    const auto beforeUnused = f.graphics->counts();
    REQUIRE(f.graphics->prepareGuide(width).columns == initial.columns);
    REQUIRE(f.graphics->counts().stages == beforeUnused.stages);
    REQUIRE(f.graphics->counts().dependencyMeshes == beforeUnused.dependencyMeshes);

    f.bindGuide(LayerGroups::GroupSpect);
    f.library().layerChanged(LayerGroups::GroupGuideCurve, 0);
    std::unique_ptr<Mesh> retired(f.library().getCurrentMesh(LayerGroups::GroupGuideCurve));
    auto replacement = std::make_unique<Mesh>();
    replacement->deepCopy(retired.get());
    f.library().setCurrentMesh(LayerGroups::GroupGuideCurve, replacement.release());
    const auto before = f.graphics->counts();
    const auto tables = f.engine.guideRuntime().preparationCount();
    REQUIRE_FALSE(f.engine.guideRuntime().isAvailable(0));
    REQUIRE(f.graphics->prepareGuide(width).status == Source::Status::GuidesUnavailable);
    REQUIRE(f.graphics->counts().stages == before.stages);
    REQUIRE(f.graphics->counts().envelopes == before.envelopes);
    REQUIRE(f.engine.guideRuntime().preparationCount() == tables);
    f.engine.guideRuntime().prepareAllTables();
    REQUIRE(f.engine.guideRuntime().isAvailable(0));
    const auto publishedTables = f.engine.guideRuntime().preparationCount();
    REQUIRE(f.graphics->prepareGuide(width).status == Source::Status::Ready);
    REQUIRE(f.engine.guideRuntime().preparationCount() == publishedTables);
}

TEST_CASE("Guide preparation reads the membership index without rebuilding it",
          "[cycle][spectrogram-routing][guide][complexity]") {
    Fixture f;
    f.load();
    f.clearGuideBindings();
    f.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
    f.bindGuide(LayerGroups::GroupSpect);
    f.library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
    REQUIRE(f.graphics->prepare(width).status == Source::Status::Ready);
    const auto before = f.graphics->counts();
    // Only the membership owner may publish this new route. A read consumer must
    // keep using the existing index and certified Time buffers until that boundary.
    f.bindGuide(LayerGroups::GroupTime);
    REQUIRE(f.graphics->prepareGuide(width).status == Source::Status::Ready);
    REQUIRE_FALSE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve)
            .contains(LayerGroups::GroupTime));
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
    REQUIRE(f.graphics->counts().sourceLayerVisits[0] == before.sourceLayerVisits[0]);
    f.library().layerChanged(LayerGroups::GroupGuideCurve, 0);
    REQUIRE(f.library().getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve).contains(LayerGroups::GroupTime));
    REQUIRE(f.graphics->prepareGuide(width).status == Source::Status::Ready);
    REQUIRE(f.graphics->counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage] + 1);

    f.settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
    const auto preEnvelope = f.graphics->prepare(width);
    const auto preEnvelopeCounts = f.graphics->counts();
    REQUIRE(f.graphics->prepareGuide(width).columns == preEnvelope.columns);
    REQUIRE(f.graphics->counts().stages == preEnvelopeCounts.stages);
    REQUIRE(f.graphics->counts().dependencyMeshes == preEnvelopeCounts.dependencyMeshes);
}

TEST_CASE("Queued guide changes retain their edited channel after selecting another guide",
          "[cycle][spectrogram-routing][guide][guide-channel]") {
    Fixture actual;
    Fixture traced;
    for (auto* f : { &actual, &traced }) {
        f->load();
        f->clearGuideBindings();
        f->library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
        f->bindGuide(LayerGroups::GroupPhase);
        f->library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
        REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
        f->publishGuide();
    }
    const auto old = actual.graphics->publication().columns;
    Source::Request request;
    request.addGuide(0);
    REQUIRE(request.changesScratchInputs());
    actual.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 1);
    const auto before = actual.graphics->counts();
    const auto tables = actual.engine.guideRuntime().preparationCount();
    const auto rebuilds = actual.library().dependencyRebuildCount();

    SECTION("An unavailable selected guide does not reject the valid edited guide") {
        const auto target = actual.library().currentLayerTarget(LayerGroups::GroupGuideCurve);
        REQUIRE(actual.library().stampCurrentMesh(target).group == LayerGroups::GroupGuideCurve);
        REQUIRE_FALSE(actual.engine.guideRuntime().isAvailable(1));
        REQUIRE(actual.engine.guideRuntime().isAvailable(0));
        traced.downstream(false);
        const auto result = actual.graphics->prepare(width, request);
        REQUIRE(result.status == Source::Status::Ready);
        REQUIRE(result.columns->samples != old->samples);
        requireColumns(*result.columns, traced.visual().getFreqColumns());
        const auto& work = actual.graphics->counts();
        REQUIRE(work.guideDependencyQueries == before.guideDependencyQueries + 1);
        REQUIRE(work.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
        for (const int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
            REQUIRE(work.stages[stage] == before.stages[stage] + 1);
        }
    }
    SECTION("An unavailable edited guide is rejected even when the selected guide is valid") {
        actual.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
        const auto target = actual.library().currentLayerTarget(LayerGroups::GroupGuideCurve);
        REQUIRE(actual.library().stampCurrentMesh(target).group == LayerGroups::GroupGuideCurve);
        actual.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 1);
        REQUIRE_FALSE(actual.engine.guideRuntime().isAvailable(0));
        REQUIRE(actual.engine.guideRuntime().isAvailable(1));
        REQUIRE(actual.graphics->prepare(width, request).status == Source::Status::GuidesUnavailable);
        REQUIRE(actual.graphics->counts().stages == before.stages);
    }
    REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
    REQUIRE(actual.library().dependencyRebuildCount() == rebuilds);
}

TEST_CASE("Merged guide channels deduplicate requests and prepare the earliest dependent stage once",
          "[cycle][spectrogram-routing][guide][guide-channel][batch]") {
    Fixture actual;
    Fixture traced;
    for (auto* f : { &actual, &traced }) {
        f->load();
        f->clearGuideBindings();
        f->library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
        f->bindGuide(LayerGroups::GroupPhase);
        f->bindGuide(LayerGroups::GroupTime);
        f->library().getMesh(LayerGroups::GroupTime, 0)->getCubes().front()->guideCurveChans[Vertex::Amp] = 1;
        f->library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
        REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
        f->publishGuide();
        f->library().setCurrentIndex(LayerGroups::GroupGuideCurve, 1);
        f->publishGuide();
    }
    Source::Request request;
    request.addGuide(0);
    request.addGuide(1);
    request.addGuide(0);
    request.addGuide();
    traced.downstream(true);
    const auto before = actual.graphics->counts();
    const auto tables = actual.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto result = actual.graphics->prepare(width, request);
    REQUIRE(result.status == Source::Status::Ready);
    requireColumns(*result.columns, traced.visual().getFreqColumns());
    const auto& work = actual.graphics->counts();
    REQUIRE(work.guideDependencyQueries == before.guideDependencyQueries + 2);
    REQUIRE(work.publications == before.publications + 1);
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(work.stages[stage] == before.stages[stage] + 1);
    }
    REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
    requireNoCopies(copies);
}

TEST_CASE("Restoration certifies guide dependencies silently before existing library notifications",
          "[cycle][spectrogram-routing][guide][restoration]") {
    for (bool xml : { false, true }) {
        DYNAMIC_SECTION("XML=" << xml) {
            Fixture f;
            f.load();
            f.library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            const auto json = f.library().writeJSON();
            juce::XmlElement encoded("Preset");
            f.library().writeXML(&encoded);
            struct Observer : MeshLibrary::Listener {
                explicit Observer(MeshLibrary& library) : library(library) {}
                void layerGroupAdded(int) override {
                    ++added;
                    REQUIRE(library.getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve)
                            .contains(LayerGroups::GroupSpect));
                }
                void effectiveMeshChanged(int, Mesh*) override {
                    ++effective;
                    REQUIRE(library.getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve)
                            .contains(LayerGroups::GroupSpect));
                }
                void layerChanged(int, int) override { ++changed; }
                MeshLibrary& library;
                int added {};
                int effective {};
                int changed {};
            } observer(f.library());
            const auto subscription = f.library().subscribe(observer);
            REQUIRE((xml ? f.library().readXML(&encoded) : f.library().readJSON(json)));
            REQUIRE(observer.added == f.library().getNumGroups());
            REQUIRE(observer.effective == f.library().getNumGroups());
            REQUIRE(observer.changed == 0);
        }
    }
}

TEST_CASE("An unrouted Scratch edit cannot suppress co-batched effects or oscillator updates",
          "[cycle][spectrogram-routing][batch][scratch][sequence]") {
    for (auto kind : { Source::Refresh::Effects, Source::Refresh::Oscillator }) {
        DYNAMIC_SECTION("co-batched kind=" << int(kind)) {
            Fixture actual;
            Fixture traced;
            for (auto* f : { &actual, &traced }) {
                f->load("AcidStab.cyc");
                f->library().getCurrentEnvProps(LayerGroups::GroupScratch)->active = true;
                for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                    for (auto& layer : f->library().getLayerGroup(group).layers) {
                        layer.props->scratchChan = CommonEnums::Null;
                    }
                }
                f->library().layerChanged(LayerGroups::GroupScratch, -1);
                REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
            }
            growUnrelatedTime(actual, 64);
            const auto before = actual.graphics->counts();
            const auto tables = actual.engine.guideRuntime().preparationCount();
            const auto copies = MeshOperationDiagnostics::counts();
            auto previous = actual.graphics->publication().columns;
            for (int update = 1; update <= 2; ++update) {
                for (auto* f : { &actual, &traced }) {
                    for (auto* vertex : f->library().getCurrentEnvMesh(LayerGroups::GroupScratch)->getVerts()) {
                        vertex->values[Vertex::Amp] = update == 1 ? 0.25f : 0.65f;
                    }
                    auto& oscillator = f->repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
                    REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, update == 1 ? 0.21 : 0.76));
                }
                traced.scratch();
                if (kind == Source::Refresh::Effects) {
                    traced.visual().prepareStage(VisualDsp::FXStage, { width });
                } else {
                    traced.downstream(false);
                }
                Source::Request request;
                request.addEnvelope(LayerGroups::GroupScratch);
                request.add(kind);
                request.addEnvelope(LayerGroups::GroupScratch);
                request.add(kind);
                REQUIRE(request.changesScratchInputs());
                const auto result = actual.graphics->prepare(width, request);
                REQUIRE(result.status == Source::Status::Ready);
                REQUIRE(result.columns != previous);
                REQUIRE(result.columns->samples != previous->samples);
                requireColumns(*result.columns, traced.visual().getFreqColumns());
                const auto& counts = actual.graphics->counts();
                REQUIRE(counts.publications == before.publications + update);
                REQUIRE(counts.envelopeGrids == before.envelopeGrids);
                REQUIRE(counts.envelopes[LayerGroups::GroupScratch] == before.envelopes[LayerGroups::GroupScratch] + update);
                REQUIRE(counts.envelopes[LayerGroups::GroupVolume] == before.envelopes[LayerGroups::GroupVolume]);
                REQUIRE(counts.envelopes[LayerGroups::GroupPitch] == before.envelopes[LayerGroups::GroupPitch]);
                REQUIRE(counts.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]);
                REQUIRE(counts.sourceLayerVisits[0] == before.sourceLayerVisits[0]);
                REQUIRE(counts.sourceGeometryValidations[0] == before.sourceGeometryValidations[0]);
                for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage }) {
                    REQUIRE(counts.stages[stage] == before.stages[stage]
                            + (kind == Source::Refresh::Oscillator ? update : 0));
                }
                REQUIRE(counts.stages[VisualDsp::FXStage] == before.stages[VisualDsp::FXStage] + update);
                if (kind == Source::Refresh::Effects) {
                    REQUIRE(counts.oscillatorValidations == before.oscillatorValidations);
                }
                previous = result.columns;
            }
            REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
            requireNoCopies(copies);
        }
    }
}

TEST_CASE("PreProcessing batches retain Spectrum coverage when Oscillator and Effects are no-ops",
          "[cycle][spectrogram-routing][batch][spectrum][sequence]") {
    Fixture actual;
    Fixture traced;
    for (auto* f : { &actual, &traced }) {
        f->load("AcidStab.cyc");
        f->settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
        REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
    }
    growUnrelatedTime(actual, 64);
    const auto before = actual.graphics->counts();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto tables = actual.engine.guideRuntime().preparationCount();
    auto previous = actual.graphics->publication().columns;
    REQUIRE(actual.graphics->prepare(width, Source::Request {}).columns == previous);
    for (int update = 1; update <= 2; ++update) {
        for (auto* f : { &actual, &traced }) {
            f->library().getCurrentProps(LayerGroups::GroupSpect)->range = update == 1 ? 0.18f : 0.82f;
            auto& oscillator = f->repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
            REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, update == 1 ? 0.25 : 0.8));
        }
        traced.visual().prepareStage(VisualDsp::FFTStage, { width });
        Source::Request request;
        request.add(Source::Refresh::Oscillator);
        request.add(Source::Refresh::Spectrum);
        request.add(Source::Refresh::Effects);
        const auto result = actual.graphics->prepare(width, request);
        REQUIRE(result.status == Source::Status::Ready);
        REQUIRE(result.columns != previous);
        REQUIRE(result.columns->samples != previous->samples);
        requireColumns(*result.columns, traced.visual().getFreqColumns());
        const auto& counts = actual.graphics->counts();
        REQUIRE(counts.publications == before.publications + update);
        REQUIRE(counts.stages[VisualDsp::FFTStage] == before.stages[VisualDsp::FFTStage] + update);
        for (int stage : { VisualDsp::TimeStage, VisualDsp::EnvStage, VisualDsp::FXStage }) {
            REQUIRE(counts.stages[stage] == before.stages[stage]);
        }
        REQUIRE(counts.envelopes == before.envelopes);
        REQUIRE(counts.envelopeGrids == before.envelopeGrids);
        REQUIRE(counts.sourceLayerVisits[0] == before.sourceLayerVisits[0]);
        REQUIRE(counts.sourceGeometryValidations[0] == before.sourceGeometryValidations[0]);
        previous = result.columns;
    }
    REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
    requireNoCopies(copies);
}

TEST_CASE("Guide and explicit intents share ScratchUpdate and one downstream chain without removing EnvelopeDelegate",
          "[cycle][spectrogram-routing][batch][guide][parity]") {
    Fixture actual;
    Fixture traced;
    for (auto* f : { &actual, &traced }) {
        f->load();
        f->clearGuideBindings();
        f->library().setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
        f->library().setCurrentIndex(LayerGroups::GroupScratch, 0);
        f->settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupScratch;
        f->bindGuide(LayerGroups::GroupScratch);
        f->library().getCurrentProps(LayerGroups::GroupTime)->scratchChan = 0;
        f->library().rebuildLayerDependencies(LayerGroups::GroupScratch);
        f->library().rebuildLayerDependencies(LayerGroups::GroupGuideCurve);
        REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
        f->publishGuide();
        auto& oscillator = f->repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
        REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, 0.4));
    }
    const auto previous = actual.graphics->publication().columns;
    traced.scratch();
    traced.envelope(LayerGroups::GroupScratch);
    traced.downstream(true);
    const auto before = actual.graphics->counts();
    const auto tables = actual.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    Source::Request request;
    request.addGuide();
    request.addEnvelope(LayerGroups::GroupScratch);
    request.add(Source::Refresh::Effects);
    request.add(Source::Refresh::Spectrum);
    request.add(Source::Refresh::Oscillator);
    REQUIRE(request.changesScratchInputs());
    const auto result = actual.graphics->prepare(width, request);
    REQUIRE(result.status == Source::Status::Ready);
    REQUIRE(result.columns->samples != previous->samples);
    requireColumns(*result.columns, traced.visual().getFreqColumns());
    const auto& counts = actual.graphics->counts();
    REQUIRE(counts.publications == before.publications + 1);
    REQUIRE(counts.guideDependencyQueries == before.guideDependencyQueries + 1);
    REQUIRE(counts.scratchDependencyQueries == before.scratchDependencyQueries + 1);
    REQUIRE(counts.envelopes[LayerGroups::GroupScratch] == before.envelopes[LayerGroups::GroupScratch] + 2);
    REQUIRE(counts.envelopes[LayerGroups::GroupVolume] == before.envelopes[LayerGroups::GroupVolume]);
    REQUIRE(counts.envelopes[LayerGroups::GroupPitch] == before.envelopes[LayerGroups::GroupPitch]);
    REQUIRE(actual.graphics->guideEnvelopePreparationRevision(LayerGroups::GroupScratch) == 1);
    REQUIRE(actual.graphics->guideEnvelopePreparationRevision(LayerGroups::GroupVolume) == 0);
    REQUIRE(actual.graphics->guideEnvelopePreparationRevision(LayerGroups::GroupPitch) == 0);
    REQUIRE(counts.envelopeGrids == before.envelopeGrids);
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(counts.stages[stage] == before.stages[stage] + 1);
    }
    REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
    requireNoCopies(copies);
}

TEST_CASE("Empty batches retain the product while cold partial and All batches restore exactly once",
          "[cycle][spectrogram-routing][batch][restoration]") {
    Fixture f;
    f.load("SimpleBass.cyc");
    const Source::Request empty;
    REQUIRE_FALSE(empty.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, empty).columns == nullptr);
    REQUIRE(f.graphics->counts().stages == std::array<std::uint64_t, 4> {});
    Source::Request partial;
    partial.add(Source::Refresh::Spectrum);
    partial.add(Source::Refresh::Effects);
    REQUIRE_FALSE(partial.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, partial).status == Source::Status::Ready);
    const auto before = f.graphics->counts();
    const auto publication = f.graphics->publication().columns;
    REQUIRE(before.stages == std::array<std::uint64_t, 4> { 1, 1, 1, 1 });
    REQUIRE(before.guideDependencyQueries == 0);
    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        REQUIRE(f.graphics->guideEnvelopePreparationRevision(group) == 0);
    }
    REQUIRE(f.graphics->prepare(width + 8, Source::Request {}).columns == publication);
    REQUIRE(f.graphics->counts().stages == before.stages);
    Source::Request all;
    all.add(Source::Refresh::All);
    all.add(Source::Refresh::Oscillator);
    all.addEnvelope(LayerGroups::GroupScratch);
    all.addGuide();
    REQUIRE(all.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, all).status == Source::Status::Ready);
    const auto& counts = f.graphics->counts();
    REQUIRE(counts.envelopeGrids == before.envelopeGrids + 1);
    REQUIRE(counts.guideDependencyQueries == before.guideDependencyQueries + 1);
    REQUIRE(counts.scratchDependencyQueries == before.scratchDependencyQueries);
    REQUIRE(counts.publications == before.publications + 1);
    for (std::size_t group = 0; group < counts.envelopes.size(); ++group) {
        REQUIRE(counts.envelopes[group] == before.envelopes[group] + 1);
    }
    for (int stage = VisualDsp::TimeStage; stage <= VisualDsp::FXStage; ++stage) {
        REQUIRE(counts.stages[stage] == before.stages[stage] + 1);
    }
    const auto certified = f.graphics->publication();
    const auto certifiedCounts = counts;
    Source::Request display;
    display.selectDisplayMode();
    REQUIRE_FALSE(display.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, display).columns == certified.columns);
    REQUIRE(f.graphics->counts().stages == certifiedCounts.stages);
    Source::Request invalid;
    invalid.addEnvelope(LayerGroups::GroupWavePitch);
    REQUIRE(invalid.changesScratchInputs());
    REQUIRE(f.graphics->prepare(width, invalid).status == Source::Status::SourceUnavailable);
    REQUIRE(f.graphics->counts().stages == certifiedCounts.stages);
    REQUIRE(f.graphics->counts().envelopes == certifiedCounts.envelopes);
}

TEST_CASE("Full spectrogram preparation retains independently captured production-size original C1 samples",
          "[cycle][spectrogram-routing][frozen-c1]") {
    const char* reference = std::getenv("AMARANTH_SPECTROGRAM_C1_FRAME");
    if (reference == nullptr) {
        SKIP("Supply the independent width493 C1 frame evidence directory");
    }
    Fixture f;
    f.load("SimpleBass.cyc");
    const auto result = f.graphics->prepare(493);
    REQUIRE(result.status == Source::Status::Ready);
    REQUIRE(result.columns->records.size() == 493);
    juce::MemoryBlock original;
    REQUIRE(juce::File(juce::String::fromUTF8(reference)).getChildFile("c1-prepared-samples.f32").loadFileAsData(original));
    REQUIRE(original.getSize() == result.columns->samples.size() * sizeof(float));
    REQUIRE(std::memcmp(original.getData(), result.columns->samples.data(), original.getSize()) == 0);
    juce::MemoryBlock records;
    REQUIRE(juce::File(juce::String::fromUTF8(reference)).getChildFile("c1-prepared-records.bin").loadFileAsData(records));
    REQUIRE(records.getSize() == result.columns->records.size() * 20);
    const auto* bytes = static_cast<const char*>(records.getData());
    for (const auto& record : result.columns->records) {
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

TEST_CASE("Explicit E3 EnvelopeDelegate keeps Scratch dependency origin separate and preserves mixed work",
          "[cycle][spectrogram-routing][envelope-delegate-origin][scratch][parity]") {
    for (int mode : { 0, 1, 2, 3 }) {
        DYNAMIC_SECTION("Delegate0 dependency1 mixed2 reverseMixed3 mode=" << mode) {
            Fixture actual;
            Fixture traced;
            for (auto* f : { &actual, &traced }) {
                f->load("SimpleBass.cyc");
                f->settings().getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupScratch;
                f->settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
                f->library().getCurrentEnvProps(LayerGroups::GroupScratch)->active = true;
                for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                    for (auto& layer : f->library().getLayerGroup(group).layers) {
                        layer.props->scratchChan = 0;
                    }
                }
                f->library().rebuildLayerDependencies(LayerGroups::GroupScratch);
                REQUIRE(f->graphics->prepare(width).status == Source::Status::Ready);
            }
            const bool dependency = mode != 0;
            const bool delegate = mode != 1;
            const auto before = actual.graphics->counts();
            const auto copies = MeshOperationDiagnostics::counts();
            const auto tables = actual.engine.guideRuntime().preparationCount();
            for (int update = 1; update <= 2; ++update) {
                for (auto* f : { &actual, &traced }) {
                    for (auto* vertex : f->library().getCurrentEnvMesh(LayerGroups::GroupScratch)->getVerts()) {
                        vertex->values[Vertex::Amp] = update == 1 ? 0.25f : 0.65f;
                    }
                }
                // Trace the original source nodes independently of request/plan:
                // ScratchUpdate first only when requested, then EnvelopeDelegate,
                // then exactly one original downstream chain.
                if (dependency) {
                    traced.scratch();
                }
                if (delegate) {
                    traced.envelope(LayerGroups::GroupScratch);
                }
                traced.downstream(dependency);
                Source::Request request;
                const auto target = actual.library().currentLayerTarget(LayerGroups::GroupScratch);
                if (delegate && mode != 3) {
                    request.addEnvelope(target, Source::EnvelopeOrigin::Delegate);
                }
                if (dependency) {
                    request.addEnvelope(target);
                    request.addEnvelope(target);
                }
                if (delegate) {
                    request.addEnvelope(target, Source::EnvelopeOrigin::Delegate);
                }
                REQUIRE(request.changesScratchInputs() == dependency);
                const auto result = actual.graphics->prepare(width, request);
                REQUIRE(result.status == Source::Status::Ready);
                REQUIRE(result.timeColumns != nullptr);
                REQUIRE(result.columns != nullptr);
                requireColumns(*result.timeColumns, traced.visual().getTimeColumns());
                requireColumns(*result.columns, traced.visual().getFreqColumns());
                const auto& counts = actual.graphics->counts();
                REQUIRE(counts.stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage]
                        + (dependency ? update : 0));
                for (int stage : { VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
                    REQUIRE(counts.stages[stage] == before.stages[stage] + update);
                }
                REQUIRE(counts.scratchDependencyQueries == before.scratchDependencyQueries
                        + (dependency ? update : 0));
                REQUIRE(counts.envelopes[LayerGroups::GroupScratch] == before.envelopes[LayerGroups::GroupScratch]
                        + update * (int(dependency) + int(delegate)));
                REQUIRE(counts.publications == before.publications + update);
                if (!dependency) {
                    REQUIRE(counts.sourceLayerVisits[0] == before.sourceLayerVisits[0]);
                    REQUIRE(counts.sourceGeometryValidations[0] == before.sourceGeometryValidations[0]);
                }
            }
            REQUIRE(actual.engine.guideRuntime().preparationCount() == tables);
            requireNoCopies(copies);
        }
    }
}
