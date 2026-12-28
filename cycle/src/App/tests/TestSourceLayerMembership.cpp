#include <array>
#include <memory>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/OscillatorLayerState.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../SourceLayerMembership.h"

namespace {
    using Membership = SourceLayerMembership;
    using Kind = Membership::Kind;

    struct Fixture {
        Fixture() {
            engine.initialiseCold(1);
            const auto file = juce::File(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Downfall.cyc");
            REQUIRE(engine.repository().get<Document>("Document").open(file.getFullPathName()));
            membership = std::make_unique<Membership>(engine.repository());
        }

        MeshLibrary& library() { return engine.repository().get<MeshLibrary>("MeshLibrary"); }
        OscillatorLayerState& layers() { return engine.repository().get<OscillatorLayerState>("OscillatorLayerState"); }

        ColdBootstrapProof::PrivateHome home;
        juce::ScopedJuceInitialiser_GUI events;
        CycleEngineBootstrap engine;
        std::unique_ptr<Membership> membership;
    };

    struct Publications final : MeshLibrary::Listener {
        Publications(MeshLibrary& library, SynthAudioSource& audio) : library(library), audio(audio) {}

        void layerAdded(int group, int) override {
            ++added;
            checkGate(group);
        }
        void layerRemoved(int group, int) override {
            ++removed;
            selectedClear = library.getSelectedByType(group).empty();
            checkGate(group);
        }
        void effectiveMeshChanged(int, Mesh*) override { ++effective; }

        void checkGate(int) {
            std::thread check([this] {
                modelReleased = library.getLock().tryEnter();
                if (modelReleased) {
                    library.getLock().exit();
                }
                audioHeld = !audio.getLock().tryEnter();
                if (!audioHeld) {
                    audio.getLock().exit();
                }
            });
            check.join();
        }

        MeshLibrary& library;
        SynthAudioSource& audio;
        int added {};
        int removed {};
        int effective {};
        bool selectedClear {};
        bool modelReleased {};
        bool audioHeld {};
    };

    void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }
}

TEST_CASE("Source append retains the selected mesh and creates original factory defaults under the existing audio boundary",
          "[cycle][source-layer-membership][append][lifecycle]") {
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
        CAPTURE(group);
        Fixture fixture;
        const auto context = fixture.layers().selection(group).source;
        const auto count = fixture.library().getLayerGroup(group).size();
        REQUIRE(count == 2);
        auto* original = fixture.library().getCurrentMesh(group);
        REQUIRE_FALSE(original->getVerts().empty());
        auto* selectedVertex = original->getVerts().front();
        fixture.library().getSelectedByType(group).push_back(selectedVertex);
        Publications publications(fixture.library(), fixture.engine.audioSource());
        const auto subscription = fixture.library().subscribe(publications);
        std::vector<juce::SynthesiserVoice*> voices;
        for (int index = 0; index < fixture.engine.audioSource().synth.getNumVoices(); ++index) {
            voices.push_back(fixture.engine.audioSource().synth.getVoice(index));
        }
        const auto copies = MeshOperationDiagnostics::counts();
        const auto guides = fixture.engine.guideRuntime().preparationCount();
        int accepted = 0;
        const auto result = fixture.membership->add(context, [&](Kind kind, const auto& target) {
            REQUIRE(kind == Kind::Append);
            REQUIRE(fixture.library().isCurrentLayerTarget(target));
            REQUIRE(fixture.library().getLayerGroup(group).size() == count);
            ++accepted;
        });
        REQUIRE(result);
        REQUIRE(result.kind == Kind::Append);
        REQUIRE_FALSE(result.selectedBindingChanged);
        REQUIRE(result.current.slot == context.slot);
        REQUIRE(fixture.library().getCurrentMesh(group) == original);
        REQUIRE(fixture.library().getSelectedByType(group) == std::vector<Vertex*> { selectedVertex });
        REQUIRE(fixture.library().getLayerGroup(group).size() == count + 1);
        const auto& appended = fixture.library().getLayer(group, count);
        REQUIRE(appended.mesh->getNumVerts() == 0);
        REQUIRE(appended.mesh->getCubes().empty());
        REQUIRE(appended.props->active);
        REQUIRE(appended.props->pan.getTargetValue() == 0.5f);
        REQUIRE(appended.props->range == 0.5f);
        REQUIRE(accepted == 1);
        REQUIRE(publications.added == 1);
        REQUIRE(publications.effective == 1);
        REQUIRE(publications.removed == 0);
        REQUIRE(publications.modelReleased);
        REQUIRE(publications.audioHeld);
        REQUIRE(fixture.engine.audioSource().synth.getNumVoices() == int(voices.size()));
        for (int index = 0; index < int(voices.size()); ++index) {
            REQUIRE(fixture.engine.audioSource().synth.getVoice(index) == voices[static_cast<std::size_t>(index)]);
        }
        REQUIRE_FALSE(fixture.engine.hasGraphicRasterizers());
        REQUIRE(fixture.engine.guideRuntime().preparationCount() == guides);
        requireNoCopies(copies);
    }
}

TEST_CASE("Source erase and reset-last distinguish binding retirement from integer selection while clearing dead vertex selection",
          "[cycle][source-layer-membership][remove][lifecycle]") {
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
        CAPTURE(group);
        Fixture fixture;
        const auto first = fixture.layers().selection(group).source;
        auto* remaining = fixture.library().getMesh(group, 1);
        REQUIRE_FALSE(remaining->getVerts().empty());
        auto& selected = fixture.library().getSelectedByType(group);
        selected.push_back(fixture.library().getCurrentMesh(group)->getVerts().front());
        Publications publications(fixture.library(), fixture.engine.audioSource());
        const auto subscription = fixture.library().subscribe(publications);
        const auto copies = MeshOperationDiagnostics::counts();
        const auto erased = fixture.membership->remove(first, [&](Kind kind, const auto& target) {
            REQUIRE(kind == Kind::Erase);
            REQUIRE(fixture.library().isCurrentLayerTarget(target));
            REQUIRE_FALSE(fixture.library().getCurrentMesh(group)->getVerts().empty());
        });
        REQUIRE(erased.kind == Kind::Erase);
        REQUIRE(erased.selectedBindingChanged);
        REQUIRE(erased.current.layer == 0);
        REQUIRE(fixture.library().getCurrentMesh(group) == remaining);
        REQUIRE(selected.empty());
        REQUIRE(publications.removed == 1);
        REQUIRE(publications.selectedClear);
        REQUIRE(publications.modelReleased);
        REQUIRE(publications.audioHeld);
        selected.push_back(remaining->getVerts().front());
        const auto reset = fixture.membership->remove(erased.current, [&](Kind kind, const auto& target) {
            REQUIRE(kind == Kind::ResetLast);
            REQUIRE(fixture.library().isCurrentLayerTarget(target));
            REQUIRE(fixture.library().getCurrentMesh(group) == remaining);
        });
        REQUIRE(reset.kind == Kind::ResetLast);
        REQUIRE(reset.selectedBindingChanged);
        REQUIRE(reset.current.layer == 0);
        REQUIRE(reset.current.slot != erased.current.slot);
        REQUIRE(fixture.library().getLayerGroup(group).size() == 1);
        REQUIRE(fixture.library().getCurrentMesh(group)->getNumVerts() == 0);
        REQUIRE(selected.empty());
        REQUIRE(publications.removed == 1);
        REQUIRE(publications.added == 0);
        REQUIRE(publications.effective == 0);
        REQUIRE_FALSE(fixture.engine.hasGraphicRasterizers());
        requireNoCopies(copies);
    }
}

TEST_CASE("Source membership rejects stale or non-source contexts before acceptance and tolerates retirement inside its hook",
          "[cycle][source-layer-membership][targets]") {
    Fixture fixture;
    const int group = LayerGroups::GroupSpect;
    const auto stale = fixture.layers().selection(group).source;
    fixture.library().setCurrentIndex(group, 1);
    int accepted = 0;
    const auto hook = [&](Kind, const auto&) { ++accepted; };
    REQUIRE_FALSE(fixture.membership->add(stale, hook));
    REQUIRE_FALSE(fixture.membership->remove(stale, hook));
    REQUIRE_FALSE(fixture.membership->remove(fixture.library().currentLayerTarget(LayerGroups::GroupScratch), hook));
    REQUIRE(accepted == 0);
    const auto current = fixture.layers().selection(group).source;
    const auto count = fixture.library().getLayerGroup(group).size();
    REQUIRE_FALSE(fixture.membership->remove(current, [&](Kind, const auto&) {
        fixture.library().setCurrentIndex(group, 0);
        ++accepted;
    }));
    REQUIRE(accepted == 1);
    REQUIRE(fixture.library().getLayerGroup(group).size() == count);
}
