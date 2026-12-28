#include <functional>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../GuideCurveGraphicSource.h"
#include "../GuideLayerMembership.h"

namespace {

constexpr int group = LayerGroups::GroupGuideCurve;
using Membership = GuideLayerMembership;

struct Fixture {
    Fixture() {
        engine.initialiseCold(1);
        REQUIRE(document().open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
        library().setCurrentIndex(group, 0);
        graphic().prepareCurrent();
    }
    SingletonRepo& repo() { return engine.repository(); }
    Document& document() { return repo().get<Document>("Document"); }
    MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
    GuideCurveRuntime& guides() { return engine.guideRuntime(); }
    GuideCurveGraphicSource& graphic() { return engine.constructGuideGraphicSource(); }
    Membership membership() { return { repo(), graphic() }; }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
};

struct Publications final : MeshLibrary::Listener {
    explicit Publications(Fixture& fixture) : fixture(fixture) {}
    void layerAdded(int id, int index, MeshLibrary::ChangeCause cause) override {
        if (id == group) {
            ++added;
            check(cause);
            if (onAdded) {
                onAdded(index);
            }
        }
    }
    void layerRemoved(int id, int index, MeshLibrary::ChangeCause cause) override {
        if (id == group) {
            ++removed;
            check(cause);
            if (onRemoved) {
                onRemoved(index);
            }
        }
    }
    void effectiveMeshChanged(int id, Mesh*, MeshLibrary::ChangeCause cause) override {
        if (id == group && cause == MeshLibrary::ChangeCause::PreparedMembership) {
            ++effective;
        }
    }
    void layerChanged(int id, int, MeshLibrary::ChangeCause cause, int) override {
        if (id == group && cause == MeshLibrary::ChangeCause::PreparedMembership) {
            ++changed;
        }
    }
    void check(MeshLibrary::ChangeCause cause) {
        REQUIRE(cause == MeshLibrary::ChangeCause::PreparedMembership);
        std::thread probe([&] {
            modelReleased = fixture.library().getLock().tryEnter();
            if (modelReleased) {
                fixture.library().getLock().exit();
            }
            audioHeld = !fixture.engine.audioSource().getLock().tryEnter();
            if (!audioHeld) {
                fixture.engine.audioSource().getLock().exit();
            }
        });
        probe.join();
    }

    Fixture& fixture;
    std::function<void(int)> onAdded;
    std::function<void(int)> onRemoved;
    int added {};
    int removed {};
    int effective {};
    int changed {};
    bool modelReleased {};
    bool audioHeld {};
};

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

void requireParameters(const GuideCurveTableParameters& actual, const GuideCurveTableParameters& expected) {
    REQUIRE(actual.noiseLevel == expected.noiseLevel);
    REQUIRE(actual.verticalOffsetLevel == expected.verticalOffsetLevel);
    REQUIRE(actual.phaseOffsetLevel == expected.phaseOffsetLevel);
    REQUIRE(actual.seed == expected.seed);
}

}

TEST_CASE("Guide append publishes original defaults and one completed bulk preparation while retaining selection",
          "[cycle][guide-membership][append][publication]") {
    Fixture fixture;
    auto owner = fixture.membership();
    const auto context = fixture.library().currentLayerTarget(group);
    const int count = fixture.library().getLayerGroup(group).size();
    REQUIRE(count == 10);
    auto* original = fixture.library().getCurrentMesh(group);
    auto* vertex = original->getVerts().front();
    fixture.library().getSelectedByType(group).push_back(vertex);
    const auto fills = fixture.guides().preparationCount();
    const auto bakes = fixture.guides().waveformPreparationCount();
    const auto authored = fixture.graphic().counts().authoredUpdates;
    const auto rebuilds = fixture.library().dependencyRebuildCount();
    const auto copies = MeshOperationDiagnostics::counts();
    auto& watcher = fixture.repo().get<EditWatcher>("EditWatcher");
    watcher.reset();
    Publications publications(fixture);
    auto subscription = fixture.library().subscribe(publications);
    publications.onAdded = [&](int index) {
        REQUIRE(index == count);
        REQUIRE(watcher.getHaveEdited());
        REQUIRE(fixture.guides().size() == count + 1);
        REQUIRE(fixture.guides().preparationCount() == fills + count + 1);
        auto* mesh = fixture.library().getMesh(group, index);
        REQUIRE(mesh->getNumVerts() == 2);
        REQUIRE(mesh->getVerts()[0]->values[Vertex::Phase] == float(GuideCurveMesh::padding));
        REQUIRE(mesh->getVerts()[1]->values[Vertex::Phase] == 1.f - float(GuideCurveMesh::padding));
        for (const auto* point : mesh->getVerts()) {
            REQUIRE(point->values[Vertex::Amp] == 0.5f);
            REQUIRE(point->values[Vertex::Curve] == 1.f);
        }
        REQUIRE(fixture.graphic().preparedCurrent().status == GuideCurveGraphicSource::Status::Ready);
    };
    const auto result = owner.add(context, [&](Membership::Kind kind, const auto& target) {
        REQUIRE(kind == Membership::Kind::Append);
        REQUIRE(fixture.library().isCurrentLayerTarget(target));
        watcher.setHaveEditedWithoutUndo(true);
        return true;
    });
    REQUIRE(result.kind == Membership::Kind::Append);
    REQUIRE_FALSE(result.selectedBindingChanged);
    REQUIRE_FALSE(result.globalRefresh);
    REQUIRE(result.current.slot == context.slot);
    REQUIRE(fixture.library().getCurrentMesh(group) == original);
    REQUIRE(fixture.library().getSelectedByType(group) == std::vector<Vertex*> { vertex });
    REQUIRE(fixture.guides().waveformPreparationCount() == bakes + count + 1);
    REQUIRE(fixture.graphic().counts().authoredUpdates == authored + 1);
    REQUIRE(fixture.library().dependencyRebuildCount() == rebuilds);
    REQUIRE(publications.added == 1);
    REQUIRE(publications.effective == 1);
    REQUIRE(publications.modelReleased);
    REQUIRE(publications.audioHeld);
    REQUIRE_FALSE(watcher.getUndoManager().canUndo());
    requireNoCopies(copies);
}

TEST_CASE("Guide erase repairs references and shifts parameters before its first publication",
          "[cycle][guide-membership][erase][publication]") {
    Fixture fixture;
    auto owner = fixture.membership();
    fixture.library().setCurrentIndex(group, 3);
    fixture.graphic().prepareCurrent();
    auto* timeCube = fixture.library().getMesh(LayerGroups::GroupTime, 0)->getCubes().front();
    auto* phaseCube = fixture.library().getMesh(LayerGroups::GroupPhase, 0)->getCubes().front();
    timeCube->guideCurveChans[Vertex::Amp] = 3;
    phaseCube->guideCurveChans[Vertex::Amp] = 6;
    fixture.library().rebuildLayerDependencies(group);
    const auto nextParameters = fixture.guides().parameters(4);
    const auto context = fixture.library().currentLayerTarget(group);
    fixture.library().getSelectedByType(group).push_back(fixture.library().getCurrentMesh(group)->getVerts().front());
    const auto fills = fixture.guides().preparationCount();
    const auto bakes = fixture.guides().waveformPreparationCount();
    const auto rebuilds = fixture.library().dependencyRebuildCount();
    const auto copies = MeshOperationDiagnostics::counts();
    Publications publications(fixture);
    auto subscription = fixture.library().subscribe(publications);
    publications.onRemoved = [&](int index) {
        REQUIRE(index == 3);
        REQUIRE(timeCube->guideCurveChans[Vertex::Amp] == -1);
        REQUIRE(phaseCube->guideCurveChans[Vertex::Amp] == 5);
        REQUIRE(fixture.library().getSelectedByType(group).empty());
        REQUIRE(fixture.guides().preparationCount() == fills + 9);
        REQUIRE(fixture.library().dependencyRebuildCount() == rebuilds + 1);
        requireParameters(fixture.guides().parameters(3), nextParameters);
        REQUIRE(fixture.graphic().preparedCurrent().status == GuideCurveGraphicSource::Status::Ready);
    };
    const auto result = owner.remove(context);
    REQUIRE(result.kind == Membership::Kind::Erase);
    REQUIRE(result.selectedBindingChanged);
    REQUIRE(result.globalRefresh);
    REQUIRE(result.current.layer == 3);
    REQUIRE(fixture.library().getLayerGroup(group).size() == 9);
    REQUIRE(fixture.guides().size() == 9);
    REQUIRE(fixture.guides().waveformPreparationCount() == bakes + 9);
    REQUIRE(publications.removed == 1);
    REQUIRE(publications.changed == 1);
    REQUIRE(publications.modelReleased);
    REQUIRE(publications.audioHeld);
    requireNoCopies(copies);
}

TEST_CASE("Guide index zero retains its parameters and reset-last keeps an empty factory mesh without fake removal",
          "[cycle][guide-membership][zero][reset-last]") {
    Fixture fixture;
    auto owner = fixture.membership();
    const auto original = fixture.guides().parameters(0);
    REQUIRE(owner.remove(fixture.library().currentLayerTarget(group)).globalRefresh);
    requireParameters(fixture.guides().parameters(0), original);
    REQUIRE(fixture.guides().size() == 10);
    REQUIRE(fixture.library().getLayerGroup(group).size() == 9);
    while (fixture.library().getLayerGroup(group).size() > 1) {
        fixture.library().setCurrentIndex(group, fixture.library().getLayerGroup(group).size() - 1);
        REQUIRE(owner.remove(fixture.library().currentLayerTarget(group)));
    }
    requireParameters(fixture.guides().parameters(0), original);
    Publications publications(fixture);
    auto subscription = fixture.library().subscribe(publications);
    const auto fills = fixture.guides().preparationCount();
    const auto bakes = fixture.guides().waveformPreparationCount();
    const auto context = fixture.library().currentLayerTarget(group);
    const auto result = owner.remove(context);
    REQUIRE(result.kind == Membership::Kind::ResetLast);
    REQUIRE(result.globalRefresh);
    REQUIRE(result.selectedBindingChanged);
    REQUIRE(fixture.library().getLayerGroup(group).size() == 1);
    REQUIRE(fixture.library().getCurrentMesh(group)->getNumVerts() == 0);
    REQUIRE(fixture.library().getCurrentMesh(group)->getCubes().empty());
    requireParameters(fixture.guides().parameters(0), original);
    REQUIRE(fixture.guides().preparationCount() == fills + 1);
    REQUIRE(fixture.guides().waveformPreparationCount() == bakes + 1);
    REQUIRE(fixture.graphic().preparedCurrent().status == GuideCurveGraphicSource::Status::Empty);
    REQUIRE(publications.removed == 0);
    REQUIRE(publications.changed == 1);

    const auto sole = fixture.library().currentLayerTarget(group);
    const auto beforeNested = fixture.guides().preparationCount();
    const auto erased = owner.remove(sole, [&](Membership::Kind kind, const auto& target) {
        REQUIRE(kind == Membership::Kind::ResetLast);
        REQUIRE(owner.add(target));
        REQUIRE(fixture.library().isCurrentLayerTarget(target));
        return true;
    });
    REQUIRE(erased.kind == Membership::Kind::Erase);
    REQUIRE(erased.globalRefresh);
    REQUIRE(fixture.library().getLayerGroup(group).size() == 1);
    REQUIRE(fixture.library().getCurrentMesh(group)->getNumVerts() == 2);
    REQUIRE(fixture.library().isCurrentLayerTarget(erased.current));
    REQUIRE(fixture.guides().preparationCount() == beforeNested + 3);
    REQUIRE(publications.removed == 1);
    REQUIRE(publications.changed == 2);
}

TEST_CASE("Guide membership copies its target and stops before resources change when acceptance retires",
          "[cycle][guide-membership][stale][lifetime]") {
    Fixture fixture;
    auto owner = fixture.membership();
    auto context = fixture.library().currentLayerTarget(group);
    const auto original = context;
    const auto fills = fixture.guides().preparationCount();
    const auto parameters = fixture.guides().size();
    REQUIRE_FALSE(owner.remove(context, [](auto, const auto&) { return false; }));
    REQUIRE(fixture.guides().preparationCount() == fills);
    REQUIRE(fixture.guides().size() == parameters);
    REQUIRE_FALSE(owner.remove(context, [&](auto, const auto&) {
        fixture.library().setCurrentIndex(group, 1);
        return true;
    }));
    REQUIRE(fixture.guides().size() == parameters);
    REQUIRE(fixture.guides().preparationCount() == fills);
    fixture.library().setCurrentIndex(group, 0);
    REQUIRE(owner.add(context, [&](auto, const auto&) { context = {}; return true; }));
    REQUIRE(fixture.library().isCurrentLayerTarget(original));
    const auto current = fixture.library().currentLayerTarget(group);
    std::uint64_t loadedFills {};
    REQUIRE_FALSE(owner.remove(current, [&](auto, const auto&) {
        REQUIRE(fixture.document().open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
        loadedFills = fixture.guides().preparationCount();
        return true;
    }));
    REQUIRE(fixture.guides().preparationCount() == loadedFills);
    REQUIRE(fixture.library().getLayerGroup(group).size() == 10);
}
