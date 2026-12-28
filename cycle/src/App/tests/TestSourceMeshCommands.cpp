#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../Directories.h"
#include "../SourceMeshCommands.h"
#include "../../Util/CycleEnums.h"

namespace {

using Commands = SourceMeshCommands;
using OwnedMesh = MeshPresetCatalog<Mesh>::OwnedMesh;

struct Fixture {
    Fixture() {
        engine.initialiseCold(1);
        engine.constructDirectories();
        engine.constructVisualDsp();
        engine.constructGraphicRasterizers();
        engine.initialiseGraphicServices();
        const auto file = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/presets/Downfall.cyc");
        REQUIRE(engine.repository().get<Document>("Document").open(file.getFullPathName()));
        chooser = std::make_unique<SourceMeshChooserSession>(engine.repository());
        commands = std::make_unique<Commands>(engine.repository(), *chooser);
    }

    MeshLibrary& library() { return engine.repository().get<MeshLibrary>("MeshLibrary"); }
    Settings& settings() { return engine.repository().get<Settings>("Settings"); }
    EditWatcher& watcher() { return engine.repository().get<EditWatcher>("EditWatcher"); }

    OwnedMesh resource(const juce::String& name) {
        MeshPresetCatalog<Mesh> catalog("mesh");
        const auto directory = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/waveform");
        catalog.appendDirectory(directory);
        for (const auto& entry : catalog.entries()) {
            if (entry.file.getFileName() == name) {
                return catalog.readSelection(entry.id);
            }
        }
        FAIL("Required real waveform resource is missing");
        return {};
    }

    SourceMeshChooserSession::Token open(int group) {
        settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group != LayerGroups::GroupPhase;
        return chooser->open(library().currentLayerTarget(group));
    }

    void install(int group, const juce::String& name = "quad-saw.mesh") {
        const auto token = open(group);
        REQUIRE(token != 0);
        REQUIRE(chooser->replace(token, resource(name)));
    }

    void requireGates() {
        bool modelReleased {};
        bool audioHeld {};
        std::thread inspect([&] {
            modelReleased = library().getLock().tryEnter();
            if (modelReleased) {
                library().getLock().exit();
            }
            audioHeld = !engine.audioSource().getLock().tryEnter();
            if (!audioHeld) {
                engine.audioSource().getLock().exit();
            }
        });
        inspect.join();
        REQUIRE(modelReleased);
        REQUIRE(audioHeld);
    }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    std::unique_ptr<SourceMeshChooserSession> chooser;
    std::unique_ptr<Commands> commands;
};

struct Publication final : MeshLibrary::Listener {
    Publication(Fixture& fixture, std::vector<std::string>& order) : fixture(fixture), order(order) {}

    void effectiveMeshChanged(int, Mesh*, MeshLibrary::ChangeCause cause) override {
        fixture.requireGates();
        causes.push_back(cause);
        order.push_back("publication");
    }

    Fixture& fixture;
    std::vector<std::string>& order;
    std::vector<MeshLibrary::ChangeCause> causes;
};

void requireOneCopy(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies + 1);
    REQUIRE(after.xmlWrites == before.xmlWrites + 1);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
}

}

TEST_CASE("Source copy snapshots the effective mesh once and paste restores only the pinned durable slot",
          "[cycle][source-mesh-commands][clipboard][ownership]") {
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
        CAPTURE(group);
        Fixture fixture;
        fixture.install(group);
        auto* durable = fixture.library().getCurrentMesh(group);
        auto* props = fixture.library().getCurrentProps(group);
        auto preview = fixture.resource("triangle.mesh");
        auto expected = fixture.resource("triangle.mesh");
        expected->setVersion(Constants::MeshFormatVersion);
        fixture.watcher().reset();
        REQUIRE(fixture.library().clipboardState(group).status == MeshLibrary::ClipboardState::Status::Empty);
        auto token = fixture.open(group);
        REQUIRE(fixture.chooser->preview(token, preview.get()));
        const auto copyWork = MeshOperationDiagnostics::counts();

        REQUIRE(fixture.commands->copy(token));

        requireOneCopy(copyWork);
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(fixture.library().getEffectiveMesh(group) == durable);
        REQUIRE(fixture.library().clipboardState(group).status == MeshLibrary::ClipboardState::Status::Ready);
        const int other = group == LayerGroups::GroupTime ? LayerGroups::GroupSpect : LayerGroups::GroupTime;
        REQUIRE(fixture.library().clipboardState(other).status == MeshLibrary::ClipboardState::Status::Incompatible);
        preview->getVerts().front()->values[Vertex::Amp] += 0.31f;
        token = fixture.open(group);
        const auto previous = fixture.library().currentLayerTarget(group);
        const auto work = MeshOperationDiagnostics::counts();
        const auto guides = fixture.engine.guideRuntime().preparationCount();
        std::vector<std::string> order;
        Publication publication(fixture, order);
        const auto subscription = fixture.library().subscribe(publication);
        const auto before = [&](const auto& target, const Mesh& mesh) {
            fixture.requireGates();
            REQUIRE(fixture.library().isCurrentLayerTarget(target));
            REQUIRE(&mesh == durable);
            REQUIRE_FALSE(mesh.getVerts().empty());
            order.push_back("before");
        };
        const auto prepared = [&](const auto& result, const Mesh& mesh) {
            fixture.requireGates();
            REQUIRE(fixture.library().isCurrentLayerTarget(result.currentTarget));
            REQUIRE_FALSE(fixture.library().isLayerTarget(previous));
            REQUIRE(mesh.equals(*expected));
            order.push_back("prepared");
        };

        const auto result = fixture.commands->paste(token, before, prepared, [&] { order.push_back("finished"); });

        REQUIRE(result);
        REQUIRE(result.canonicalRefresh);
        REQUIRE(order == std::vector<std::string> { "before", "prepared", "publication", "finished" });
        REQUIRE(publication.causes == std::vector<MeshLibrary::ChangeCause> { MeshLibrary::ChangeCause::Replacement });
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(fixture.library().getCurrentProps(group) == props);
        REQUIRE(durable->equals(*expected));
        REQUIRE(fixture.engine.guideRuntime().preparationCount() == guides);
        requireOneCopy(work);
    }
}

TEST_CASE("Source Double reuses mature interior geometry once and publishes its original active realtime gate",
          "[cycle][source-mesh-commands][double][routing]") {
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
        Fixture fixture;
        for (bool active : { false, true }) {
            for (bool realtime : { false, true }) {
                CAPTURE(group, active, realtime);
                fixture.install(group);
                fixture.library().getCurrentProps(group)->active = active;
                fixture.settings().getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
                auto expected = fixture.resource("quad-saw.mesh");
                expected->twin(0.f, 0.f);
                const auto token = fixture.open(group);
                const auto previous = fixture.library().currentLayerTarget(group);
                auto* mesh = fixture.library().getCurrentMesh(group);
                const auto work = MeshOperationDiagnostics::counts();
                const auto guides = fixture.engine.guideRuntime().preparationCount();
                std::vector<std::string> order;
                Publication publication(fixture, order);
                const auto subscription = fixture.library().subscribe(publication);
                const auto before = [&](const auto&, const Mesh& old) {
                    fixture.requireGates();
                    REQUIRE(&old == mesh);
                    REQUIRE(fixture.library().isLayerTarget(previous));
                    order.push_back("before");
                };
                const auto prepared = [&](const auto& result, const Mesh& changed) {
                    fixture.requireGates();
                    REQUIRE_FALSE(fixture.library().isLayerTarget(previous));
                    REQUIRE(fixture.library().isCurrentLayerTarget(result.currentTarget));
                    REQUIRE(changed.equals(*expected));
                    order.push_back("prepared");
                };

                const auto result = fixture.commands->doubleMesh(token, before, prepared,
                        [&] { order.push_back("finished"); });

                REQUIRE(result);
                REQUIRE(result.canonicalRefresh == (active && realtime));
                REQUIRE(order == std::vector<std::string> { "before", "prepared", "publication", "finished" });
                const auto cause = active && realtime ? MeshLibrary::ChangeCause::Replacement : MeshLibrary::ChangeCause::LocalContent;
                REQUIRE(publication.causes == std::vector<MeshLibrary::ChangeCause> { cause });
                REQUIRE(fixture.library().getCurrentMesh(group) == mesh);
                REQUIRE(mesh->equals(*expected));
                REQUIRE(fixture.engine.guideRuntime().preparationCount() == guides);
                requireOneCopy(work);
            }
        }
    }
}

TEST_CASE("Source Save retains original names paths codec and clean ownership while stale form tokens cannot write",
          "[cycle][source-mesh-commands][save][stale]") {
    for (int group : { LayerGroups::GroupTime, LayerGroups::GroupPhase }) {
        Fixture fixture;
        fixture.install(group);
        auto expected = fixture.resource("quad-saw.mesh");
        expected->setVersion(Constants::MeshFormatVersion);
        const auto token = fixture.open(group);
        const auto target = fixture.library().currentLayerTarget(group);
        const auto facts = fixture.commands->saveFacts(token, "new/sub", "saved.MESH");
        REQUIRE(facts.valid);
        REQUIRE(facts.createsDirectory);
        REQUIRE_FALSE(facts.overwritesFile);
        REQUIRE(facts.location.filename == "saved.MESH.mesh");
        REQUIRE(facts.location.folder == "new/sub" + juce::File::getSeparatorString());
        const auto sourceFolder = group == LayerGroups::GroupTime ? "waveform" : "spectrum";
        const auto directory = juce::File(fixture.engine.repository().get<Directories>("Directories").getUserMeshDir())
                .getChildFile(sourceFolder).getChildFile("new/sub");
        REQUIRE(facts.location.directory == directory);
        REQUIRE_FALSE(fixture.commands->save(token, "new/sub", "  "));
        REQUIRE(fixture.chooser->valid(token));
        fixture.watcher().reset();
        const auto work = MeshOperationDiagnostics::counts();

        const auto result = fixture.commands->save(token, "new/sub", "saved.MESH");

        REQUIRE(result);
        REQUIRE(result.file == directory.getChildFile("saved.MESH.mesh"));
        REQUIRE(result.file.existsAsFile());
        REQUIRE_FALSE(fixture.chooser->valid(token));
        REQUIRE(fixture.library().isCurrentLayerTarget(target));
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
        REQUIRE(MeshOperationDiagnostics::counts().deepMeshCopies == work.deepMeshCopies);
        REQUIRE(MeshOperationDiagnostics::counts().xmlWrites == work.xmlWrites + 1);
        MeshPresetCatalog<Mesh> reloaded("mesh");
        reloaded.appendDirectory(directory);
        REQUIRE(reloaded.entries().size() == 1);
        REQUIRE(reloaded.preview(1)->equals(*expected));

        const auto stale = fixture.open(group);
        fixture.library().setCurrentIndex(group, 1);
        const auto rejectedPath = directory.getChildFile("stale.mesh");
        REQUIRE_FALSE(fixture.commands->copy(stale));
        REQUIRE_FALSE(fixture.commands->canPaste(stale));
        REQUIRE_FALSE(fixture.commands->save(stale, "new/sub", "stale"));
        REQUIRE_FALSE(fixture.commands->paste(stale));
        REQUIRE_FALSE(fixture.commands->doubleMesh(stale));
        REQUIRE_FALSE(rejectedPath.existsAsFile());
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
    }
}
