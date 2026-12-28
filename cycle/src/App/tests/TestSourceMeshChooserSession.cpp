#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/CycleMorphDocument.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Rasterization/Rasterizer/GraphicRasterizer.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../GraphicProductsSource.h"
#include "../SourceMeshChooserSession.h"
#include "../SpectrumGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Util/CycleEnums.h"

namespace {

using Chooser = SourceMeshChooserSession;
using Catalog = MeshPresetCatalog<Mesh>;
using Snapshot = Rasterization::SnapshotView;
constexpr std::array<int, 3> groups { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase };

struct Fixture {
    explicit Fixture(int group) :
            time     (engine.repository())
        ,   spectrum (engine.repository())
        ,   catalog  ("mesh")
        ,   group    (group) {
        engine.initialiseCold(1);
        engine.constructVisualDsp();
        engine.constructGraphicRasterizers();
        engine.initialiseGraphicServices();
        load("Downfall");
        settings().getGlobalSetting(AppSettings::MagnitudeDrawMode) = group != LayerGroups::GroupPhase;
        settings().getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = true;
        grid = std::make_unique<GraphicProductsSource>(engine.repository());
        REQUIRE(grid->prepare(32).status == GraphicProductsSource::Status::Ready);
        const juce::File meshes(juce::String(CYCLE_SOURCE_DIR) + "/content/mesh");
        catalog.appendDirectory(meshes.getChildFile(group == LayerGroups::GroupTime ? "waveform" : "spectrum"));
        REQUIRE(catalog.entries().size() >= 2);
        auto position = engine.morphDocument().getMorphPosition();
        position.time.setValueDirect(0.17f);
        position.time.setTargetValue(0.37f);
        rasterizer().setMorphPosition(position);
        rasterizer().setNoiseSeed(713);
        prepareBinding();
        chooser = std::make_unique<Chooser>(engine.repository());
    }

    void load(const char* name) {
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name + ".cyc");
        REQUIRE(engine.repository().get<Document>("Document").open(file.getFullPathName()));
    }
    Settings& settings() { return engine.repository().get<Settings>("Settings"); }
    MeshLibrary& library() { return engine.repository().get<MeshLibrary>("MeshLibrary"); }
    GraphicRasterizer& rasterizer() {
        return engine.repository().get<GraphicRasterizer>(group == LayerGroups::GroupTime ? "TimeRasterizer"
                : group == LayerGroups::GroupSpect ? "SpectRasterizer" : "PhaseRasterizer");
    }
    Snapshot prepareBinding() {
        return group == LayerGroups::GroupTime ? time.prepareEffectiveBinding().snapshot
                : spectrum.prepareEffectiveBinding().snapshot;
    }
    Chooser::Token open() { return chooser->open(library().currentLayerTarget(group)); }
    Mesh* candidate(int index) { return catalog.preview(catalog.entries()[static_cast<std::size_t>(index)].id); }
    void requireBinding(Mesh* mesh) { REQUIRE(rasterizer().createRenderState().mesh == mesh); }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    TimeGraphicSource time;
    SpectrumGraphicSource spectrum;
    Catalog catalog;
    std::unique_ptr<GraphicProductsSource> grid;
    std::unique_ptr<Chooser> chooser;
    int group;
};

struct Observer final : MeshLibrary::Listener {
    void effectiveMeshChanged(int, Mesh* mesh, MeshLibrary::ChangeCause cause) override {
        if (callback) {
            callback(mesh, cause);
        }
    }
    std::function<void(Mesh*, MeshLibrary::ChangeCause)> callback;
};

std::vector<float> samples(Buffer<float> values) {
    return values.empty() ? std::vector<float> {} : std::vector<float>(values.get(), values.get() + values.size());
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("Source chooser hover tickets preserve existing graphical inputs and cancel safely before catalog retirement",
          "[cycle][source-mesh-chooser][preview][complexity]") {
    for (int group : groups) {
        CAPTURE(group);
        Fixture fixture(group);
        auto* durable = fixture.library().getCurrentMesh(group);
        const auto target = fixture.library().currentLayerTarget(group);
        const auto token = fixture.open();
        REQUIRE(token != 0);
        const auto stages = fixture.grid->counts().stages;
        const auto publications = fixture.grid->counts().publications;
        const auto tables = fixture.engine.guideRuntime().preparationCount();
        const auto reads = fixture.catalog.counts().fileReads;
        const auto copies = MeshOperationDiagnostics::counts();
        REQUIRE(fixture.chooser->preview(token, fixture.candidate(0)));
        const auto first = fixture.prepareBinding();
        REQUIRE(first.isSampleable());
        const auto frozen = samples(first.waveY());
        const auto ticket = fixture.chooser->leave(token);
        REQUIRE(fixture.chooser->preview(token, fixture.candidate(1)));
        const auto second = fixture.prepareBinding();
        REQUIRE(second.isSampleable());
        REQUIRE_FALSE(fixture.chooser->revert(ticket));
        REQUIRE(fixture.library().getEffectiveMesh(group) == fixture.candidate(1));
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(fixture.library().currentLayerTarget(group).slot == target.slot);
        REQUIRE(fixture.rasterizer().getNoiseSeed() == 713);
        REQUIRE(fixture.rasterizer().getMorphPosition().time.getCurrentValue() == 0.17f);
        REQUIRE(fixture.rasterizer().getMorphPosition().time.getTargetValue() == 0.37f);
        Observer observer;
        observer.callback = [&](Mesh* mesh, MeshLibrary::ChangeCause cause) {
            if (cause == MeshLibrary::ChangeCause::Preview && mesh == durable) {
                fixture.requireBinding(durable);
                fixture.catalog.clear();
            }
        };
        const auto subscription = fixture.library().subscribe(observer);
        REQUIRE(fixture.chooser->cancel(token));
        fixture.requireBinding(durable);
        REQUIRE(fixture.library().getEffectiveMesh(group) == durable);
        REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1);
        REQUIRE_FALSE(fixture.chooser->revert(fixture.chooser->leave(token)));
        REQUIRE(fixture.catalog.counts().fileReads == reads);
        REQUIRE(fixture.grid->counts().stages == stages);
        REQUIRE(fixture.grid->counts().publications == publications);
        REQUIRE(fixture.engine.guideRuntime().preparationCount() == tables);
        requireNoCopies(copies);
        fixture.catalog.clear();
        REQUIRE(samples(first.waveY()) == frozen);
        fixture.requireBinding(durable);
    }
}

TEST_CASE("Source chooser acceptance retires preview and transfers one fresh mesh before synchronous publication",
          "[cycle][source-mesh-chooser][accept][ownership]") {
    for (int group : groups) {
        CAPTURE(group);
        Fixture fixture(group);
        const auto token = fixture.open();
        auto* previous = fixture.library().getCurrentMesh(group);
        REQUIRE(fixture.chooser->preview(token, fixture.candidate(0)));
        fixture.prepareBinding();
        auto incoming = fixture.catalog.readSelection(fixture.catalog.entries()[1].id);
        REQUIRE(incoming != nullptr);
        auto* replacement = incoming.get();
        bool published {};
        Observer observer;
        observer.callback = [&](Mesh* mesh, MeshLibrary::ChangeCause cause) {
            if (cause == MeshLibrary::ChangeCause::Replacement) {
                published = true;
                REQUIRE(mesh == replacement);
                REQUIRE(fixture.library().getLayerGroup(group).previewMesh == nullptr);
                fixture.requireBinding(replacement);
                REQUIRE(previous->getNumVerts() > 0);
            }
        };
        const auto subscription = fixture.library().subscribe(observer);
        int accepted {};
        int finished {};
        const auto result = fixture.chooser->replace(token, std::move(incoming), [&](const auto&, const Mesh& mesh) {
            ++accepted;
            REQUIRE(&mesh == replacement);
            REQUIRE(fixture.library().getCurrentMesh(group) == previous);
        }, [&] { ++finished; });
        REQUIRE(result);
        REQUIRE(published);
        REQUIRE(accepted == 1);
        REQUIRE(finished == 1);
        REQUIRE(fixture.library().isCurrentLayerTarget(result.currentTarget));
        REQUIRE(fixture.library().getCurrentMesh(group) == replacement);
        REQUIRE_FALSE(fixture.chooser->valid(token));
        fixture.catalog.clear();
        fixture.requireBinding(replacement);
        REQUIRE(fixture.prepareBinding().isSampleable());
        REQUIRE(fixture.rasterizer().getNoiseSeed() == 713);
        REQUIRE(fixture.rasterizer().getMorphPosition().time.getCurrentValue() == 0.17f);
        REQUIRE(fixture.rasterizer().getMorphPosition().time.getTargetValue() == 0.37f);
        REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1);
    }
}

TEST_CASE("Source chooser rejects redirected contexts and survives synchronous session destruction without borrowing retired candidates",
          "[cycle][source-mesh-chooser][retirement][reentry]") {
    enum class Invalidation { Selection, Domain, Load, AcceptedRedirect, PreviewDestruction, ReplacementDestruction };
    for (auto invalidation : { Invalidation::Selection, Invalidation::Domain, Invalidation::Load,
            Invalidation::AcceptedRedirect, Invalidation::PreviewDestruction, Invalidation::ReplacementDestruction }) {
        CAPTURE(int(invalidation));
        Fixture fixture(LayerGroups::GroupSpect);
        const auto token = fixture.open();
        bool callback {};
        Observer observer;
        observer.callback = [&](Mesh*, MeshLibrary::ChangeCause cause) {
            const bool destroy = invalidation == Invalidation::PreviewDestruction && cause == MeshLibrary::ChangeCause::Preview;
            const bool replace = invalidation == Invalidation::ReplacementDestruction && cause == MeshLibrary::ChangeCause::Replacement;
            if (!callback && (destroy || replace)) {
                callback = true;
                fixture.chooser.reset();
            }
        };
        const auto subscription = fixture.library().subscribe(observer);
        const bool previewed = fixture.chooser->preview(token, fixture.candidate(0));
        if (invalidation == Invalidation::PreviewDestruction) {
            REQUIRE(callback);
            REQUIRE_FALSE(previewed);
        } else {
            REQUIRE(previewed);
            fixture.prepareBinding();
            if (invalidation == Invalidation::Selection) {
                fixture.library().setCurrentIndex(fixture.group, 1);
            } else if (invalidation == Invalidation::Domain) {
                fixture.spectrum.selectDisplayMode(false);
            } else if (invalidation == Invalidation::Load) {
                fixture.load("SimpleBass");
            } else {
                auto incoming = fixture.catalog.readSelection(fixture.catalog.entries()[1].id);
                int finished {};
                const auto result = fixture.chooser->replace(token, std::move(incoming), [&](const auto&, const Mesh&) {
                    if (invalidation == Invalidation::AcceptedRedirect) {
                        fixture.library().setCurrentIndex(fixture.group, 1);
                    }
                }, [&] { ++finished; });
                REQUIRE(bool(result) == (invalidation == Invalidation::ReplacementDestruction));
                REQUIRE(finished == 1);
            }
            if (fixture.chooser != nullptr) {
                REQUIRE_FALSE(fixture.chooser->valid(token));
                fixture.chooser->cancel(token);
            }
        }
        fixture.catalog.clear();
        REQUIRE(fixture.library().getLayerGroup(fixture.group).previewMesh == nullptr);
        fixture.requireBinding(fixture.library().getCurrentMesh(fixture.group));
        REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1);
    }
}
