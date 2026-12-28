#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/GuideCurveLevelState.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../GuideCurveGraphicSource.h"

namespace {

constexpr int group = LayerGroups::GroupGuideCurve;
using Parameter = GuideCurveLevelState::Parameter;

struct Fixture {
    Fixture() {
        engine.initialiseCold(1);
        REQUIRE(document().open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
        library().setCurrentIndex(group, 0);
    }

    Document& document() { return engine.repository().get<Document>("Document"); }
    MeshLibrary& library() { return engine.repository().get<MeshLibrary>("MeshLibrary"); }
    GuideCurveRuntime& guides() { return engine.guideRuntime(); }

    ColdBootstrapProof::PrivateHome home;
    CycleEngineBootstrap engine;
};

std::vector<float> copyTable(GuideCurveRuntime& guides, int index) {
    const GuideCurveProvider::ScopedAccess access(&guides);
    const auto table = guides.getTable(index);
    return { table.get(), table.get() + table.size() };
}

void requireSame(const Buffer<float>& actual, const Buffer<float>& expected) {
    REQUIRE(actual.size() == expected.size());
    const auto difference = std::mismatch(actual.get(), actual.get() + actual.size(), expected.get());
    if (difference.first != actual.get() + actual.size()) {
        const auto index = difference.first - actual.get();
        CAPTURE(index, *difference.first, *difference.second);
        FAIL("Original selected guide rasterization differs");
    }
}

}

TEST_CASE("Shared selected guide role matches original FX samples and fills only the selected Single table",
          "[cycle][guide-frontend][guide-graphic]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& library = fixture.library();
    auto& guides = fixture.guides();
    REQUIRE(library.getLayerGroup(group).size() == 10);
    auto& source = fixture.engine.constructGuideGraphicSource();
    REQUIRE(&fixture.engine.constructGuideGraphicSource() == &source);
    const auto untouched = copyTable(guides, 9);
    const auto preparations = guides.preparationCount();
    const auto bakes = guides.waveformPreparationCount();
    const auto meshWork = MeshOperationDiagnostics::counts();
    const auto first = source.prepareCurrent();
    REQUIRE(first.status == GuideCurveGraphicSource::Status::Ready);
    REQUIRE(first.target.layer == library.getCurrentIndex(group));
    REQUIRE(guides.preparationCount() == preparations);
    REQUIRE(guides.waveformPreparationCount() == bakes);
    FXRasterizer original(nullptr, "OriginalGuideFx");
    original.cleanUp();
    original.setMesh(library.getCurrentMesh(group));
    original.performUpdate(Update);
    const auto expected = original.snapshotView();
    requireSame(first.snapshot.waveX(), expected.waveX());
    requireSame(first.snapshot.waveY(), expected.waveY());
    REQUIRE(first.snapshot.zeroIndex() == expected.zeroIndex());
    REQUIRE(first.snapshot.oneIndex() == expected.oneIndex());

    GuideCurveResources reference;
    reference.ensureCount(10);
    reference.setBuffers();
    reference.prepareTable(first.target.layer, library.getCurrentMesh(group), GuideCurveResources::Preparation::Single);
    const auto prepared = source.prepareSelectedTable();
    REQUIRE(prepared.status == GuideCurveGraphicSource::Status::Ready);
    REQUIRE(source.counts().bindings == 1);
    REQUIRE(source.counts().authoredUpdates == 2);
    REQUIRE(source.counts().singleTables == 1);
    REQUIRE(guides.preparationCount() == preparations + 1);
    REQUIRE(guides.waveformPreparationCount() == bakes);
    auto selectedTable = copyTable(guides, first.target.layer);
    const auto referenceTable = reference.getTable(first.target.layer);
    requireSame(Buffer<float>(selectedTable.data(), static_cast<int>(selectedTable.size())), referenceTable);
    REQUIRE(copyTable(guides, 9) == untouched);
    const auto retained = source.preparedCurrent();
    REQUIRE(retained.snapshot.waveY().get() == prepared.snapshot.waveY().get());
    REQUIRE(source.counts().authoredUpdates == 2);
    const auto refreshed = source.refreshBound();
    requireSame(refreshed.snapshot.waveY(), expected.waveY());
    REQUIRE(source.counts().bindings == 1);
    REQUIRE(source.counts().authoredUpdates == 3);
    REQUIRE(source.counts().singleTables == 1);
    REQUIRE(guides.preparationCount() == preparations + 1);
    const auto work = MeshOperationDiagnostics::counts();
    REQUIRE(work.deepMeshCopies == meshWork.deepMeshCopies);
    REQUIRE(work.vertexCopies == meshWork.vertexCopies);
    REQUIRE(work.jsonWrites == meshWork.jsonWrites);
}

TEST_CASE("Guide levels preserve original float mapping and reject retired current slots without preparing or copying",
          "[cycle][guide-frontend][guide-level]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& repository = fixture.engine.repository();
    auto& guides = fixture.guides();
    auto& library = fixture.library();
    auto& owner = repository.get<GuideCurveLevelState>("GuideCurveLevelState");
    const auto selected = owner.snapshot();
    REQUIRE(selected.valid());
    const auto original = guides.parameters(selected.target.layer);
    const auto preparations = guides.preparationCount();
    const auto bakes = guides.waveformPreparationCount();
    const auto meshWork = MeshOperationDiagnostics::counts();
    const bool dirty = repository.get<EditWatcher>("EditWatcher").getHaveEdited();

    const double first = original.noiseLevel == powf(0.35f, 2.f) ? 0.45 : 0.35;
    for (const double value : { first, 0.65 }) {
        const auto change = owner.setParameter(selected.target, Parameter::Noise, value);
        REQUIRE(change.accepted);
        REQUIRE(change.targetChanged);
        const auto parameters = guides.parameters(selected.target.layer);
        const float expected = powf(static_cast<float>(value), 2.f);
        REQUIRE(parameters.noiseLevel == expected);
        REQUIRE(parameters.verticalOffsetLevel == original.verticalOffsetLevel);
        REQUIRE(parameters.phaseOffsetLevel == original.phaseOffsetLevel);
        REQUIRE(parameters.seed == original.seed);
        REQUIRE(owner.parameterValue(selected.target, Parameter::Noise) == double(sqrtf(expected)));
    }
    const auto selection = owner.selection();
    const int next = (selected.target.layer + 1) % selection.count;
    REQUIRE(owner.selectLayer(selection.source, owner.selectionTarget(selection.source, next)));
    REQUIRE_FALSE(owner.isCurrentTarget(selected.target));
    REQUIRE_FALSE(owner.setParameter(selected.target, Parameter::VerticalOffset, 0.25).accepted);
    REQUIRE_FALSE(owner.parameterValue(selected.target, Parameter::Noise).has_value());
    REQUIRE(guides.parameters(selected.target.layer).verticalOffsetLevel == original.verticalOffsetLevel);
    REQUIRE_FALSE(owner.selectLayer(selection.source, owner.selectionTarget(selection.source, next)));
    REQUIRE_FALSE(owner.setParameter(selected.target, Parameter::Noise, std::numeric_limits<double>::quiet_NaN()).accepted);
    REQUIRE(guides.preparationCount() == preparations);
    REQUIRE(guides.waveformPreparationCount() == bakes);
    REQUIRE(repository.get<EditWatcher>("EditWatcher").getHaveEdited() == dirty);
    const auto work = MeshOperationDiagnostics::counts();
    REQUIRE(work.deepMeshCopies == meshWork.deepMeshCopies);
    REQUIRE(work.vertexCopies == meshWork.vertexCopies);
    REQUIRE(work.jsonWrites == meshWork.jsonWrites);
    REQUIRE(work.xmlWrites == meshWork.xmlWrites);

    REQUIRE(fixture.document().open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
    REQUIRE_FALSE(owner.setParameter(selected.target, Parameter::Noise, 0.5).accepted);
    REQUIRE_FALSE(owner.parameterValue(selected.target, Parameter::Noise).has_value());
    REQUIRE(owner.snapshot().valid());
}
