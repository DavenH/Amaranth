#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveLevelState.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../Directories.h"
#include "../GraphicProductsSource.h"
#include "../GuideCurveGraphicSource.h"
#include "../GuideMeshChooserSession.h"
#include "../GuideMeshCommands.h"
#include "../../Util/CycleEnums.h"

namespace {

constexpr int group = LayerGroups::GroupGuideCurve;
using Chooser = GuideMeshChooserSession;
using Commands = GuideMeshCommands;
using Catalog = MeshPresetCatalog<Mesh>;

struct Fixture {
    Fixture() {
        engine.initialiseCold(1);
        engine.constructDirectories();
        engine.constructVisualDsp();
        engine.constructGraphicRasterizers();
        engine.initialiseGraphicServices();
        const auto file = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/presets/Cello.cyc");
        REQUIRE(repo().get<Document>("Document").open(file.getFullPathName()));
        library().setCurrentIndex(group, 0);
        settings().getGlobalSetting(AppSettings::DrawWave) = 0;
        settings().getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
        settings().getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 1;
        auto& levels = repo().get<GuideCurveLevelState>("GuideCurveLevelState");
        const auto target = levels.snapshot().target;
        REQUIRE(levels.setParameter(target, GuideCurveLevelState::Parameter::Noise, 0.35).accepted);
        REQUIRE(levels.setParameter(target, GuideCurveLevelState::Parameter::VerticalOffset, 0.65).accepted);
        REQUIRE(levels.setParameter(target, GuideCurveLevelState::Parameter::PhaseOffset, 0.85).accepted);
        graphic().prepareSelectedTable();
        products = std::make_unique<GraphicProductsSource>(repo());
        REQUIRE(products->prepare(32).status == GraphicProductsSource::Status::Ready);
        chooser = std::make_unique<Chooser>(repo());
        commands = std::make_unique<Commands>(repo(), *chooser);
        const auto root = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/guide-curves").getFullPathName()
                + juce::File::getSeparatorString();
        catalog.open({ root, {}, {} }, "mesh", true);
        REQUIRE(entry("vibrato") > 0);
        REQUIRE(entry("wriggle") > 0);
        watcher().reset();
    }

    SingletonRepo& repo() { return engine.repository(); }
    MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
    GuideCurveRuntime& guides() { return engine.guideRuntime(); }
    GuideCurveGraphicSource& graphic() { return engine.constructGuideGraphicSource(); }
    Settings& settings() { return repo().get<Settings>("Settings"); }
    EditWatcher& watcher() { return repo().get<EditWatcher>("EditWatcher"); }
    Chooser::Token open() { return chooser->open(library().currentLayerTarget(group)); }

    int entry(const juce::String& label) const {
        for (const auto& item : catalog.entries()) {
            if (item.label == label) {
                return item.id;
            }
        }
        return 0;
    }

    Commands::Before before() {
        return [this](const auto& target, const Mesh&) {
            REQUIRE(library().isCurrentLayerTarget(target));
            watcher().setHaveEditedWithoutUndo(true);
            return true;
        };
    }

    void requireGates() {
        bool modelReleased {};
        bool audioHeld {};
        std::thread inspector([&] {
            modelReleased = library().getLock().tryEnter();
            if (modelReleased) {
                library().getLock().exit();
            }
            audioHeld = !engine.audioSource().getLock().tryEnter();
            if (!audioHeld) {
                engine.audioSource().getLock().exit();
            }
        });
        inspector.join();
        REQUIRE(modelReleased);
        REQUIRE(audioHeld);
    }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    Catalog catalog;
    std::unique_ptr<GraphicProductsSource> products;
    std::unique_ptr<Chooser> chooser;
    std::unique_ptr<Commands> commands;
};

struct Publication final : MeshLibrary::Listener {
    void effectiveMeshChanged(int owner, Mesh* mesh, MeshLibrary::ChangeCause cause) override {
        if (owner == group && callback) {
            callback(mesh, cause);
        }
    }

    std::function<void(Mesh*, MeshLibrary::ChangeCause)> callback;
};

std::vector<float> samples(Buffer<float> values) {
    return values.empty() ? std::vector<float> {} : std::vector<float>(values.get(), values.get() + values.size());
}

std::vector<float> table(GuideCurveRuntime& guides, int index) {
    const GuideCurveProvider::ScopedAccess access(&guides);
    return samples(guides.getTable(index));
}

void requireSamples(Buffer<float> actual, Buffer<float> expected) {
    REQUIRE(actual.size() == expected.size());
    for (int index = 0; index < actual.size(); ++index) {
        if (actual[index] != expected[index]) {
            CAPTURE(index, actual[index], expected[index]);
            FAIL("Guide chooser samples differ from the independent original rasterizer");
        }
    }
}

void requireOriginalCurve(Fixture& fixture, Mesh* mesh) {
    FXRasterizer original(nullptr, "OriginalGuideChooserFx");
    original.setDims(Dimensions(Vertex::Phase, Vertex::Amp));
    original.setMesh(mesh);
    original.performUpdate(Update);
    const auto expected = original.snapshotView();
    const auto actual = fixture.graphic().preparedCurrent();
    REQUIRE(actual.status == GuideCurveGraphicSource::Status::Ready);
    requireSamples(actual.snapshot.waveX(), expected.waveX());
    requireSamples(actual.snapshot.waveY(), expected.waveY());
    REQUIRE(actual.snapshot.zeroIndex() == expected.zeroIndex());
    REQUIRE(actual.snapshot.oneIndex() == expected.oneIndex());
}

void requireParameters(const GuideCurveTableParameters& actual, const GuideCurveTableParameters& expected) {
    REQUIRE(actual.noiseLevel == expected.noiseLevel);
    REQUIRE(actual.verticalOffsetLevel == expected.verticalOffsetLevel);
    REQUIRE(actual.phaseOffsetLevel == expected.phaseOffsetLevel);
    REQUIRE(actual.seed == expected.seed);
}

void requireOriginalTable(Fixture& fixture) {
    const int index = fixture.library().getCurrentIndex(group);
    GuideCurveResources original;
    original.ensureCount(fixture.guides().size());
    original.setBuffers();
    original.parameters(index) = fixture.guides().parameters(index);
    original.prepareTable(index, fixture.library().getCurrentMesh(group), GuideCurveResources::Preparation::Single);
    const GuideCurveProvider::ScopedAccess access(&fixture.guides());
    requireSamples(fixture.guides().getTable(index), original.getTable(index));
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("Guide chooser hover and stale leave tickets preserve exact authored curves without table or combined preparation",
          "[cycle][guide-mesh-chooser][preview][complexity]") {
    Fixture fixture;
    auto* durable = fixture.library().getCurrentMesh(group);
    const auto target = fixture.library().currentLayerTarget(group);
    const auto token = fixture.open();
    REQUIRE(token != 0);
    const auto fills = fixture.guides().preparationCount();
    const auto bulk = fixture.guides().waveformPreparationCount();
    const auto single = fixture.graphic().counts().singleTables;
    const auto canonical = fixture.products->counts().stages;
    const auto firstTable = table(fixture.guides(), 0);
    const auto otherTable = table(fixture.guides(), 9);
    const auto reads = fixture.catalog.counts().fileReads;
    const auto work = MeshOperationDiagnostics::counts();
    auto* vibrato = fixture.catalog.preview(fixture.entry("vibrato"));
    REQUIRE(fixture.chooser->preview(token, vibrato));
    requireOriginalCurve(fixture, vibrato);
    const auto first = fixture.graphic().preparedCurrent().snapshot;
    const auto frozen = samples(first.waveY());
    const auto ticket = fixture.chooser->leave(token);
    auto* wriggle = fixture.catalog.preview(fixture.entry("wriggle"));
    REQUIRE(fixture.chooser->preview(token, wriggle));
    requireOriginalCurve(fixture, wriggle);
    REQUIRE_FALSE(fixture.chooser->revert(ticket));
    REQUIRE(fixture.library().getEffectiveMesh(group) == wriggle);
    REQUIRE(fixture.library().getCurrentMesh(group) == durable);
    REQUIRE(fixture.library().isCurrentLayerTarget(target));
    REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1);
    REQUIRE(fixture.chooser->cancel(token));
    requireOriginalCurve(fixture, durable);
    fixture.catalog.clear();
    REQUIRE(samples(first.waveY()) == frozen);
    REQUIRE(fixture.guides().preparationCount() == fills);
    REQUIRE(fixture.guides().waveformPreparationCount() == bulk);
    REQUIRE(fixture.graphic().counts().singleTables == single);
    REQUIRE(fixture.products->counts().stages == canonical);
    REQUIRE(table(fixture.guides(), 0) == firstTable);
    REQUIRE(table(fixture.guides(), 9) == otherTable);
    REQUIRE(fixture.catalog.counts().fileReads == reads);
    REQUIRE_FALSE(fixture.watcher().getHaveEdited());
    requireNoCopies(work);
}

TEST_CASE("Guide chooser fresh acceptance prepares one original Single table and coherent dirty ownership before publication",
          "[cycle][guide-mesh-chooser][accept][publication]") {
    Fixture fixture;
    const auto token = fixture.open();
    auto* previous = fixture.library().getCurrentMesh(group);
    const int entry = fixture.entry("vibrato");
    auto* preview = fixture.catalog.preview(entry);
    REQUIRE(fixture.chooser->preview(token, preview));
    const auto levels = fixture.guides().parameters(0);
    const auto untouched = table(fixture.guides(), 9);
    const auto bulk = fixture.guides().waveformPreparationCount();
    const auto fills = fixture.guides().preparationCount();
    const auto singles = fixture.graphic().counts().singleTables;
    const auto canonical = fixture.products->counts().stages;
    const auto reads = fixture.catalog.counts().fileReads;
    auto incoming = fixture.catalog.readSelection(entry);
    REQUIRE(incoming != nullptr);
    auto* replacement = incoming.get();
    REQUIRE(replacement != preview);
    bool published {};
    int prepared {};
    int finished {};
    Publication observer;
    observer.callback = [&](Mesh* mesh, MeshLibrary::ChangeCause cause) {
        if (cause == MeshLibrary::ChangeCause::PreparedContent) {
            published = true;
            REQUIRE(finished == 1);
            fixture.requireGates();
            REQUIRE(mesh == replacement);
            REQUIRE(fixture.watcher().getHaveEdited());
            REQUIRE(fixture.library().getLayerGroup(group).previewMesh == nullptr);
            REQUIRE(previous->getNumVerts() > 0);
            REQUIRE(fixture.guides().preparationCount() == fills + 1);
            requireOriginalCurve(fixture, replacement);
            requireOriginalTable(fixture);
        }
    };
    auto subscription = fixture.library().subscribe(observer);
    const auto result = fixture.chooser->replace(token, std::move(incoming), fixture.before(),
            [&](const auto& change, const Mesh& mesh) {
                ++prepared;
                REQUIRE(finished == 1);
                fixture.requireGates();
                REQUIRE(fixture.library().isCurrentLayerTarget(change.currentTarget));
                REQUIRE(&mesh == replacement);
                requireParameters(fixture.guides().parameters(0), levels);
            }, [&] { ++finished; });
    REQUIRE(result);
    REQUIRE(result.canonicalRefresh);
    REQUIRE(prepared == 1);
    REQUIRE(finished == 1);
    REQUIRE(published);
    REQUIRE(fixture.library().getCurrentMesh(group) == replacement);
    REQUIRE(fixture.library().getEffectiveMesh(group) == replacement);
    REQUIRE_FALSE(fixture.chooser->valid(token));
    REQUIRE(fixture.catalog.counts().fileReads == reads + 1);
    REQUIRE(fixture.guides().preparationCount() == fills + 1);
    REQUIRE(fixture.guides().waveformPreparationCount() == bulk);
    REQUIRE(fixture.graphic().counts().singleTables == singles + 1);
    REQUIRE(fixture.products->counts().stages == canonical);
    REQUIRE(table(fixture.guides(), 9) == untouched);
    REQUIRE_FALSE(fixture.watcher().getUndoManager().canUndo());
}

TEST_CASE("Guide chooser cancellation during preview publication retires the binding before its catalog is released",
          "[cycle][guide-mesh-chooser][retirement][callback]") {
    Fixture fixture;
    auto* durable = fixture.library().getCurrentMesh(group);
    const auto token = fixture.open();
    auto* candidate = fixture.catalog.preview(fixture.entry("wriggle"));
    const auto fills = fixture.guides().preparationCount();
    const auto bulk = fixture.guides().waveformPreparationCount();
    const auto canonical = fixture.products->counts().stages;
    bool cancelled {};
    Publication observer;
    observer.callback = [&](Mesh* mesh, MeshLibrary::ChangeCause cause) {
        if (!cancelled && cause == MeshLibrary::ChangeCause::Preview && mesh == candidate) {
            cancelled = true;
            REQUIRE(fixture.chooser->cancel(token));
            requireOriginalCurve(fixture, durable);
            fixture.catalog.clear();
        }
    };
    auto subscription = fixture.library().subscribe(observer);
    REQUIRE_FALSE(fixture.chooser->preview(token, candidate));
    REQUIRE(cancelled);
    REQUIRE(fixture.catalog.entries().empty());
    REQUIRE(fixture.library().getLayerGroup(group).previewMesh == nullptr);
    REQUIRE(fixture.library().getEffectiveMesh(group) == durable);
    requireOriginalCurve(fixture, durable);
    REQUIRE(fixture.guides().preparationCount() == fills);
    REQUIRE(fixture.guides().waveformPreparationCount() == bulk);
    REQUIRE(fixture.products->counts().stages == canonical);
    REQUIRE_FALSE(fixture.chooser->valid(token));
    REQUIRE_FALSE(fixture.watcher().getHaveEdited());
}

TEST_CASE("Guide chooser replacement balances Before refusal and preserves a callback's successor preview",
          "[cycle][guide-mesh-chooser][replacement-lifecycle][callback]") {
    for (bool successor : { false, true }) {
        CAPTURE(successor);
        Fixture fixture;
        auto* durable = fixture.library().getCurrentMesh(group);
        const auto token = fixture.open();
        auto* first = fixture.catalog.preview(fixture.entry("vibrato"));
        auto* second = fixture.catalog.preview(fixture.entry("wriggle"));
        REQUIRE(fixture.chooser->preview(token, first));
        auto incoming = fixture.catalog.readSelection(fixture.entry("vibrato"));
        REQUIRE(incoming != nullptr);
        const auto canonical = fixture.products->counts().stages;
        const auto fills = fixture.guides().preparationCount();
        const auto singles = fixture.graphic().counts().singleTables;
        Chooser::Token next {};
        int finished {};
        int prepared {};

        const auto result = fixture.chooser->replace(token, std::move(incoming),
                [&](const auto& target, const Mesh&) {
                    REQUIRE(fixture.library().isCurrentLayerTarget(target));
                    if (successor) {
                        next = fixture.open();
                        REQUIRE(next != 0);
                        REQUIRE(next != token);
                        REQUIRE(fixture.chooser->preview(next, second));
                    }
                    return successor;
                }, [&](const auto&, const Mesh&) { ++prepared; }, [&] { ++finished; });

        REQUIRE_FALSE(result);
        REQUIRE(finished == 1);
        REQUIRE(prepared == 0);
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(fixture.library().getEffectiveMesh(group) == (successor ? second : first));
        REQUIRE(fixture.chooser->valid(successor ? next : token));
        requireOriginalCurve(fixture, successor ? second : first);
        REQUIRE(fixture.guides().preparationCount() == fills);
        REQUIRE(fixture.graphic().counts().singleTables == singles);
        REQUIRE(fixture.products->counts().stages == canonical);
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
        REQUIRE(fixture.chooser->cancel(successor ? next : token));
    }
}

TEST_CASE("Guide Copy Double Paste and Save use real padded geometry and retain original Single and realtime distinctions",
          "[cycle][guide-mesh-chooser][commands][persistence]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture reference;
        auto* doubled = reference.library().getCurrentMesh(group);
        // The original command twins the loaded version-1 mesh directly. An
        // extra deepCopy first would replace its version through the XML codec.
        doubled->twin(GuideCurveMesh::padding, GuideCurveMesh::padding);
        Fixture fixture;
        fixture.settings().getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        const auto levels = fixture.guides().parameters(0);
        const auto bulk = fixture.guides().waveformPreparationCount();
        const auto canonical = fixture.products->counts().stages;
        auto* durable = fixture.library().getCurrentMesh(group);
        auto clipboard = fixture.catalog.readSelection(fixture.entry("vibrato"));
        REQUIRE(clipboard != nullptr);
        auto token = fixture.open();
        REQUIRE(fixture.chooser->preview(token, fixture.catalog.preview(fixture.entry("vibrato"))));
        REQUIRE(fixture.commands->copy(token));
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(fixture.library().getEffectiveMesh(group) == durable);
        const auto fills = fixture.guides().preparationCount();
        const auto singles = fixture.graphic().counts().singleTables;
        token = fixture.open();
        const auto doubledResult = fixture.commands->doubleMesh(token, fixture.before());
        REQUIRE(doubledResult);
        REQUIRE(doubledResult.canonicalRefresh == realtime);
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        CAPTURE(durable->getVersion(), doubled->getVersion(),
                durable->getName().toStdString(), doubled->getName().toStdString());
        REQUIRE(durable->equals(*doubled));
        REQUIRE(fixture.watcher().getHaveEdited());
        REQUIRE(fixture.guides().preparationCount() == fills + 1);
        REQUIRE(fixture.graphic().counts().singleTables == singles + 1);
        requireOriginalCurve(fixture, durable);
        requireOriginalTable(fixture);
        requireParameters(fixture.guides().parameters(0), levels);

        token = fixture.open();
        REQUIRE(fixture.commands->canPaste(token));
        const auto pasted = fixture.commands->paste(token, fixture.before());
        REQUIRE(pasted);
        REQUIRE(pasted.canonicalRefresh);
        REQUIRE(fixture.library().getCurrentMesh(group) == durable);
        REQUIRE(durable->equals(*clipboard));
        REQUIRE(fixture.guides().preparationCount() == fills + 2);
        REQUIRE(fixture.graphic().counts().singleTables == singles + 2);
        requireOriginalCurve(fixture, durable);
        requireOriginalTable(fixture);
        requireParameters(fixture.guides().parameters(0), levels);
        fixture.watcher().reset();
        token = fixture.open();
        const auto saved = fixture.commands->save(token, "typed", "saved-guide");
        REQUIRE(saved);
        REQUIRE(saved.file.existsAsFile());
        const auto directory = juce::File(fixture.repo().get<Directories>("Directories").getUserMeshDir())
                .getChildFile("guide-curves").getChildFile("typed");
        REQUIRE(saved.file == directory.getChildFile("saved-guide.mesh"));
        REQUIRE_FALSE(fixture.watcher().getHaveEdited());
        REQUIRE_FALSE(fixture.watcher().getUndoManager().canUndo());
        Catalog reloaded("mesh", true);
        reloaded.appendDirectory(directory);
        REQUIRE(reloaded.entries().size() == 1);
        REQUIRE(reloaded.preview(reloaded.entries().front().id)->equals(*clipboard));
        REQUIRE(fixture.guides().preparationCount() == fills + 2);
        REQUIRE(fixture.guides().waveformPreparationCount() == bulk);
        REQUIRE(fixture.products->counts().stages == canonical);
    }
}

TEST_CASE("Guide in-place commands refuse retired leases even when their durable target is unchanged",
          "[cycle][guide-mesh-chooser][mutation-lifecycle][callback]") {
    Fixture fixture;
    auto& library = fixture.library();
    auto* durable = library.getCurrentMesh(group);
    const auto original = library.currentLayerTarget(group);
    std::vector<std::array<float, Vertex::numElements>> initial;
    for (const auto* vertex : durable->getVerts()) {
        std::array<float, Vertex::numElements> coordinates;
        std::copy_n(vertex->values, coordinates.size(), coordinates.begin());
        initial.push_back(coordinates);
    }
    const auto identities = durable->getVerts();
    auto clipboard = fixture.catalog.readSelection(fixture.entry("vibrato"));
    REQUIRE(clipboard != nullptr);
    REQUIRE_FALSE(durable->equals(*clipboard));
    library.copyToClipboard(clipboard.get(), group);
    const auto token = fixture.open();
    REQUIRE(token != 0);
    const auto fills = fixture.guides().preparationCount();
    const auto bulk = fixture.guides().waveformPreparationCount();
    const auto single = fixture.graphic().counts().singleTables;
    const auto canonical = fixture.products->counts().stages;
    const auto untouched = table(fixture.guides(), 9);
    const auto copies = MeshOperationDiagnostics::counts();
    bool refuse {};
    bool destroy {};
    SECTION("An ordinary Before refusal stays balanced") {
        refuse = true;
    }
    SECTION("A same-target successor remains retirement even after it closes") {}
    SECTION("Before may destroy the chooser and command projection") {
        destroy = true;
    }
    int before {};
    int finished {};
    int prepared {};
    int publications {};
    Publication observer;
    observer.callback = [&](Mesh*, MeshLibrary::ChangeCause cause) {
        publications += cause == MeshLibrary::ChangeCause::PreparedContent;
    };
    auto subscription = library.subscribe(observer);
    const auto result = fixture.commands->paste(token, [&](const auto& target, const Mesh& mesh) {
        ++before;
        REQUIRE(library.isCurrentLayerTarget(target));
        REQUIRE(&mesh == durable);
        fixture.requireGates();
        if (destroy) {
            fixture.commands.reset();
            fixture.chooser.reset();
        } else if (!refuse) {
            const auto successor = fixture.open();
            REQUIRE(successor != 0);
            REQUIRE(successor != token);
            REQUIRE(fixture.chooser->valid(successor));
            REQUIRE(fixture.chooser->cancel(successor));
            REQUIRE_FALSE(fixture.chooser->valid(successor));
        }
        return !refuse;
    }, [&](const auto&, const Mesh&) { ++prepared; }, [&] {
        ++finished;
        fixture.requireGates();
    });
    REQUIRE(before == 1);
    REQUIRE(finished == 1);
    CHECK_FALSE(result);
    CHECK(prepared == 0);
    CHECK(publications == 0);
    REQUIRE(library.getCurrentMesh(group) == durable);
    CHECK(library.isCurrentLayerTarget(original));
    CHECK(durable->getVerts() == identities);
    if (durable->getVerts().size() == initial.size()) {
        for (std::size_t index = 0; index < initial.size(); ++index) {
            for (std::size_t coordinate = 0; coordinate < initial[index].size(); ++coordinate) {
                CHECK(durable->getVerts()[index]->values[coordinate] == initial[index][coordinate]);
            }
        }
    } else {
        FAIL_CHECK("A retired command replaced the original point count");
    }
    CHECK(fixture.guides().preparationCount() == fills);
    CHECK(fixture.guides().waveformPreparationCount() == bulk);
    CHECK(fixture.graphic().counts().singleTables == single);
    REQUIRE(fixture.products->counts().stages == canonical);
    REQUIRE(table(fixture.guides(), 9) == untouched);
    REQUIRE_FALSE(fixture.watcher().getHaveEdited());
    REQUIRE_FALSE(fixture.watcher().getUndoManager().canUndo());
    requireNoCopies(copies);
}
