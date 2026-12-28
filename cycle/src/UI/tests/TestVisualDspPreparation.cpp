#include <array>
#include <cmath>
#include <type_traits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/CycleOscillatorDocument.h>
#include <App/CyclePresetPreparation.h>
#include <App/Doc/Document.h>
#include <App/EnvelopeGraphicSource.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/PathRepo.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Util/CycleEnums.h>

#include "../VisualDsp.h"
#include "../../App/tests/Support/ColdBootstrapTestHome.h"

namespace {

constexpr int widthPixels = 40;
constexpr std::array<int, 3> oscillatorGroups {
    LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase
};
constexpr std::array<int, 3> envelopeGroups {
    LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch
};

struct ColumnImage {
    float x;
    int midiKey;
    std::vector<float> samples;

    bool operator==(const ColumnImage& other) const {
        return x == other.x && midiKey == other.midiKey && samples == other.samples;
    }
};

std::vector<ColumnImage> copyColumns(const std::vector<Column>& columns) {
    std::vector<ColumnImage> result;
    for (const auto& column : columns) {
        REQUIRE(std::isfinite(column.normL2()));
        result.push_back({ column.x, column.midiKey, { column.get(), column.get() + column.size() } });
    }
    return result;
}

struct Fixture {
    explicit Fixture(bool publishPaths = false, int panelResolution = VisualDsp::defaultScratchPanelResolution) {
        engine.initialiseCold(1);
        auto& repository = repo();
        if (publishPaths) {
            paths = new PathRepo(&repository);
            repository.add(paths);
            paths->init();
        }
        for (size_t index = 0; index < rasterizers.size(); ++index) {
            static const std::array<const char*, 3> names {
                "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer"
            };
            auto* rasterizer = new GraphicRasterizer(&repository, names[index], oscillatorGroups[index], index == 0, 0.f);
            repository.add(rasterizer);
            rasterizer->setGuideCurveProvider(&engine.guideRuntime());
            rasterizer->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
            rasterizers[index] = rasterizer;
        }
        visual = new VisualDsp(&repository, paths, panelResolution);
        repository.add(visual);
        visual->init();
    }

    SingletonRepo& repo() { return engine.repository(); }
    MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
    Settings& settings() { return repo().get<Settings>("Settings"); }

    void load() {
        const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/AcidStab.cyc");
        REQUIRE(repo().get<Document>("Document").open(preset.getFullPathName()));
        CyclePresetPreparation(repo()).prepareEffectMeshes();
        EnvelopeGraphicSource(repo()).rebindCurrentMeshes();
        for (int group : envelopeGroups) {
            envelopeSource().envelopeRasterizer(group)->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        }
        settings().getGlobalSetting(AppSettings::DrawWave) = false;
        settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
        engine.morphDocument().setPrimaryDimension(Vertex::Time);
        REQUIRE(engine.morphDocument().snapshot().primaryAxis == Vertex::Time);
    }

    EnvelopeGraphicSource envelopeSource() { return EnvelopeGraphicSource(repo()); }

    void prepareInputs(int width) {
        for (size_t index = 0; index < rasterizers.size(); ++index) {
            rasterizers[index]->setMesh(library().getEffectiveMesh(oscillatorGroups[index]));
            rasterizers[index]->pullModPositionAndAdjust();
        }
        MorphPosition position = engine.morphDocument().getMorphPosition();
        position.resetTime();
        for (int group : envelopeGroups) {
            envelopeSource().envelopeRasterizer(group)->setMorphPosition(position);
        }
        visual->rasterizeAllEnvs(width);
    }

    void prepareAll(const VisualDsp::Preparation& preparation) {
        const juce::ScopedLock lock(visual->getCalculationLock());
        prepareInputs(preparation.surfaceWidthPixels);
        for (auto stage : { VisualDsp::TimeStage, VisualDsp::EnvStage, VisualDsp::FFTStage, VisualDsp::FXStage }) {
            visual->prepareStage(stage, preparation);
        }
    }

    std::vector<ColumnImage> frequency(bool magnitudes, int stage = ViewStages::PostFX) {
        auto& mode = settings().getGlobalSetting(AppSettings::MagnitudeDrawMode);
        auto& view = settings().getGlobalSetting(AppSettings::ViewStage);
        const int oldMode = mode;
        const int oldView = view;
        mode = magnitudes;
        view = stage;
        auto result = copyColumns(visual->getFreqColumns());
        mode = oldMode;
        view = oldView;
        return result;
    }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    std::array<GraphicRasterizer*, 3> rasterizers {};
    VisualDsp* visual {};
    PathRepo* paths {};
};

void requireNoCopiesOrSerialization(const MeshOperationDiagnostics::Counts& before) {
    if (!MeshOperationDiagnostics::enabled()) {
        WARN("Mesh copy/serialization counters are disabled; numeric assertions still run.");
        return;
    }
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("VisualDsp prepares real cold-engine spectral products without presentation services",
        "[cycle][visual-dsp][preparation]") {
    STATIC_REQUIRE_FALSE(std::is_base_of_v<juce::Timer, VisualDsp>);
    int axis = Vertex::Time;
    SECTION("Time-axis spectrum") {
        axis = Vertex::Time;
    }
    SECTION("Red-axis variable-length columns") {
        axis = Vertex::Red;
    }
    SECTION("Blue-axis spectrum") {
        axis = Vertex::Blue;
    }

    Fixture fixture;
    fixture.load();
    fixture.engine.morphDocument().setPrimaryDimension(axis);
    const auto morph = fixture.engine.morphDocument().snapshot();
    const auto guidePreparations = fixture.engine.guideRuntime().preparationCount();
    const auto before = MeshOperationDiagnostics::counts();

    fixture.prepareAll({ widthPixels });

    const auto magnitudes = fixture.frequency(true);
    const auto phases = fixture.frequency(false);
    REQUIRE(magnitudes.size() == widthPixels);
    REQUIRE(phases.size() == magnitudes.size());
    REQUIRE(magnitudes.front().samples.size() > 1);
    if (axis == Vertex::Red) {
        REQUIRE(magnitudes.front().midiKey < magnitudes.back().midiKey);
        REQUIRE(magnitudes.front().samples.size() > magnitudes.back().samples.size());
    }
    REQUIRE(fixture.visual->getTimeColumns().size() == widthPixels);
    REQUIRE(fixture.visual->getFreqArray().normL2() > 0.f);
    REQUIRE(fixture.engine.morphDocument().snapshot().values == morph.values);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guidePreparations);
    REQUIRE(fixture.repo().get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
    requireNoCopiesOrSerialization(before);

    const auto preEffects = fixture.frequency(true, ViewStages::PostSpectrum);
    auto& oscillator = fixture.repo().get<CycleOscillatorDocument>("CycleOscillatorDocument");
    const double nextGain = oscillator.commandValue(CycleOscillatorDocument::Volume) < 0.5 ? 0.85 : 0.15;
    REQUIRE(oscillator.setParameter(CycleOscillatorDocument::Volume, nextGain));
    {
        const juce::ScopedLock lock(fixture.visual->getCalculationLock());
        fixture.visual->prepareStage(VisualDsp::FXStage, { widthPixels });
    }
    REQUIRE(fixture.frequency(true) != magnitudes);
    REQUIRE(fixture.frequency(true, ViewStages::PostSpectrum) == preEffects);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guidePreparations);
    requireNoCopiesOrSerialization(before);
}

TEST_CASE("VisualDsp retains explicit stage reduction and restores the full-resolution product",
        "[cycle][visual-dsp][preparation]") {
    Fixture fixture;
    fixture.load();
    fixture.prepareAll({ widthPixels });
    const auto fullMagnitudes = fixture.frequency(true);
    const auto fullPhases = fixture.frequency(false);
    const int fullPhaseScale = fixture.visual->getPhaseScaleFactor();
    const auto before = MeshOperationDiagnostics::counts();
    const auto guidePreparations = fixture.engine.guideRuntime().preparationCount();

    fixture.prepareAll({ widthPixels, { true, true, true, true } });
    const int reduction = fixture.settings().getGlobalSetting(AppSettings::ReductionFactor);
    REQUIRE(fixture.visual->getTimeColumns().size() == widthPixels / reduction);
    REQUIRE(fixture.frequency(true).size() == widthPixels / reduction);
    REQUIRE(fixture.visual->getEnvelopeResolution() == widthPixels);
    REQUIRE(fixture.visual->getPhaseScaleFactor() == fullPhaseScale);

    fixture.prepareAll({ widthPixels });
    REQUIRE(fixture.frequency(true) == fullMagnitudes);
    REQUIRE(fixture.frequency(false) == fullPhases);
    REQUIRE(fixture.visual->getPhaseScaleFactor() == fullPhaseScale);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guidePreparations);
    requireNoCopiesOrSerialization(before);
}

TEST_CASE("VisualDsp scratch path publication does not change numeric preparation",
        "[cycle][visual-dsp][preparation]") {
    Fixture headless;
    Fixture withPaths(true, 64);
    headless.load();
    withPaths.load();
    headless.prepareAll({ widthPixels });
    withPaths.prepareAll({ widthPixels });

    REQUIRE(withPaths.frequency(true) == headless.frequency(true));
    REQUIRE(withPaths.frequency(false) == headless.frequency(false));
    REQUIRE(withPaths.visual->getPhaseScaleFactor() == headless.visual->getPhaseScaleFactor());
    const auto& publication = withPaths.paths->getScratchContext(0);
    const auto& numeric = withPaths.visual->getScratchContext(0);
    REQUIRE(publication.gridBuffer.get() == numeric.gridBuffer.get());
    REQUIRE(publication.panelBuffer.get() == numeric.panelBuffer.get());
    REQUIRE(publication.gridBuffer.size() == widthPixels);
    REQUIRE(publication.panelBuffer.size() == 64);
    REQUIRE(publication.gridBuffer.normDiffL2(headless.visual->getScratchContext(0).gridBuffer) == 0.f);
}
