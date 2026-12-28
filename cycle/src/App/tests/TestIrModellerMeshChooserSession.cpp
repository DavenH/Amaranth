#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updateable.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/IrModellerTestSupport.h"
#include "../CycleEngineBootstrap.h"
#include "../IrModellerGraphicSource.h"
#include "../IrModellerMeshChooserSession.h"
#include "../IrModellerMeshCommands.h"

namespace {

using Chooser = IrModellerMeshChooserSession;
using Commands = IrModellerMeshCommands;
using Catalog = MeshPresetCatalog<Mesh>;
using IrModellerTestSupport::floatBytes;
constexpr int group = LayerGroups::GroupIrModeller;
constexpr int blockSize = 128;

struct RawWork final : Updateable::Listener {
    void preUpdateHook(int type) override {
        updates += type == Update;
    }
    int updates {};
};

struct Fixture {
    explicit Fixture(bool enabled = true) : graphic(engine.repository()) {
        engine.initialiseCold(1);
        auto& settings = repo().get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = false;
        MeshDefaults::initialiseIfNeeded(&repo(), group, durable());
        effect().bufferSizeChanged(blockSize);
        REQUIRE(effect().parameters().readJSON(effect().parameters().writeJSON()));
        effect().setParameter(IrModeller::Length, IrModeller::calcKnobValue(1024));
        effect().setEnabled(enabled);
        effect().setMeshAndUpdate(durable());
        drainAudio();
        REQUIRE(graphic.prepareRaw(library().currentLayerTarget(group)));
        REQUIRE(effect().isEnabled() == enabled);
        REQUIRE(effect().graphicProduct() != nullptr);
        effect().rasterizerUpdates().addListener(&rawWork);
        const auto root = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/ir-modeller").getFullPathName()
                + juce::File::getSeparatorString();
        catalog.open({ root, {}, {} }, "mesh", true);
        REQUIRE(entry("blip-short") > 0);
        REQUIRE(entry("brickwall") > 0);
        chooser = std::make_unique<Chooser>(repo());
        commands = std::make_unique<Commands>(repo(), *chooser);
    }

    SingletonRepo& repo() { return engine.repository(); }
    MeshLibrary& library() { return repo().get<MeshLibrary>("MeshLibrary"); }
    IrModeller& effect() { return repo().get<IrModeller>("IrModeller"); }
    Mesh* durable() { return library().getCurrentMesh(group); }
    Chooser::Token open() { return chooser->open(library().currentLayerTarget(group)); }
    void drainAudio() {
        juce::AudioSampleBuffer audio(2, blockSize);
        audio.clear();
        audio.setSample(0, 0, 1.f);
        effect().process(audio);
    }
    int entry(const juce::String& label) const {
        for (const auto& row : catalog.entries()) {
            if (row.label == label) {
                return row.id;
            }
        }
        return 0;
    }
    Chooser::OwnedMesh read(const juce::String& label) {
        auto mesh = catalog.readSelection(entry(label));
        REQUIRE(mesh != nullptr);
        return mesh;
    }

    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    RawWork rawWork;
    CycleEngineBootstrap engine;
    Catalog catalog;
    IrModellerGraphicSource graphic;
    std::unique_ptr<Chooser> chooser;
    std::unique_ptr<Commands> commands;
};

bool equal(const juce::var& lhs, const juce::var& rhs) {
    return juce::JSON::toString(lhs) == juce::JSON::toString(rhs);
}

std::vector<float> samples(Buffer<float> values) {
    return values.empty() ? std::vector<float> {} : std::vector<float>(values.get(), values.get() + values.size());
}

using Coordinates = std::array<float, Vertex::numElements>;

std::vector<Coordinates> coordinates(const Mesh& mesh) {
    std::vector<Coordinates> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::copy_n(mesh.getVerts()[index]->values, Vertex::numElements, result[index].begin());
    }
    return result;
}

bool rasterizePending(Fixture& fixture) {
    const auto pending = ConvTest::pendingState(fixture.effect(), fixture.durable(),
            fixture.library().getEffectiveMesh(group));
    const auto actions = PresetJson::property(pending, "actions");
    REQUIRE(actions.getArray() != nullptr);
    for (const auto& action : *actions.getArray()) {
        const auto* values = action.getArray();
        REQUIRE(values != nullptr);
        if (int(values->getReference(0)) == IrModeller::rasterize) {
            return bool(values->getReference(1));
        }
    }
    FAIL("IR rasterize action was not observed");
    return false;
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

void requireImportedWave(const juce::var& expected, IrModeller& effect) {
    const auto actual = ConvTest::state(effect);
    for (const char* field : { "waveLoaded", "usingWave", "waveSampleRate", "loadedPath", "waveChannels", "waveLeft", "waveRight" }) {
        CAPTURE(field);
        REQUIRE(equal(PresetJson::property(actual, field), PresetJson::property(expected, field)));
    }
}

struct Publication final : MeshLibrary::Listener {
    void effectiveMeshChanged(int owner, Mesh* mesh, MeshLibrary::ChangeCause cause) override {
        if (owner == group && callback) {
            callback(mesh, cause);
        }
    }
    std::function<void(Mesh*, MeshLibrary::ChangeCause)> callback;
};

}

TEST_CASE("IR replacement detaches catalog aliases before Written and completes one owner request before Content",
          "[cycle][ir-mesh-chooser-session][replacement][lifetime]") {
    Fixture fixture;
    bool destroySession {};
    SECTION("Written releases its catalog") {}
    SECTION("Written also destroys the chooser and command projection") {
        destroySession = true;
    }
    const auto token = fixture.open();
    REQUIRE(token != 0);
    REQUIRE(fixture.chooser->preview(token, fixture.catalog.preview(fixture.entry("blip-short"))));
    fixture.drainAudio();
    const auto previousRaw = fixture.effect().renderProduct();
    const auto previousSamples = samples(previousRaw.waveY());
    REQUIRE_FALSE(previousSamples.empty());
    auto incoming = fixture.read("brickwall");
    auto* replacement = incoming.get();
    auto* previous = fixture.durable();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guideFills = fixture.engine.guideRuntime().preparationCount();
    std::vector<std::string> order;
    std::shared_ptr<const IrModellerGraphicProduct> preparedGraphic;
    Publication observer;
    observer.callback = [&](Mesh* mesh, MeshLibrary::ChangeCause cause) {
        if (cause == MeshLibrary::ChangeCause::PreparedContent) {
            order.emplace_back("Content");
            REQUIRE(mesh == replacement);
            REQUIRE(fixture.effect().usesMesh(replacement));
            REQUIRE(fixture.effect().graphicProduct() == preparedGraphic);
            REQUIRE(rasterizePending(fixture));
        }
    };
    const auto subscription = fixture.library().subscribe(observer);
    Chooser::Callbacks callbacks;
    callbacks.before = [&](const auto&, const Mesh& mesh, bool retainVertices) {
        order.emplace_back("Before");
        REQUIRE(&mesh == previous);
        REQUIRE_FALSE(retainVertices);
        return true;
    };
    callbacks.written = [&](const auto& result, const Mesh& mesh) {
        order.emplace_back("Written");
        REQUIRE(&mesh == replacement);
        REQUIRE_FALSE(result.bindingPrepared);
        REQUIRE(fixture.effect().usesMesh(replacement));
        const auto currentRaw = fixture.effect().renderProduct();
        REQUIRE(samples(currentRaw.waveY()) == previousSamples);
        fixture.catalog.clear();
        REQUIRE(samples(previousRaw.waveY()) == previousSamples);
        if (destroySession) {
            fixture.commands.reset();
            fixture.chooser.reset();
        }
    };
    callbacks.finished = [&] {
        order.emplace_back("Finished");
        preparedGraphic = fixture.effect().graphicProduct();
        REQUIRE(preparedGraphic != nullptr);
        REQUIRE(rasterizePending(fixture));
    };
    callbacks.selection = [&](const auto& result, const Mesh&) {
        order.emplace_back("Selection");
        REQUIRE(result.bindingPrepared);
        REQUIRE_FALSE(result.sourceIrRequested);
    };
    callbacks.prepared = [&](const auto& result, const Mesh&) {
        order.emplace_back("Prepared");
        REQUIRE(result.bindingPrepared);
        REQUIRE(result.sourceIrRequested);
    };
    const auto result = fixture.chooser->replace(token, std::move(incoming), callbacks);
    REQUIRE(result);
    REQUIRE(result.bindingPrepared);
    REQUIRE(result.sourceIrRequested);
    REQUIRE(order == std::vector<std::string> { "Before", "Written", "Finished", "Content", "Selection", "Prepared" });
    REQUIRE(fixture.durable() == replacement);
    REQUIRE(fixture.library().getEffectiveMesh(group) == replacement);
    REQUIRE(samples(previousRaw.waveY()) == previousSamples);
    REQUIRE(fixture.rawWork.updates == 0);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guideFills);
    requireNoCopies(copies);
}

TEST_CASE("IR Paste preserves Selection source phase then prepares graphic and deferred audio bytes",
          "[cycle][ir-mesh-chooser-session][paste][source]") {
    Fixture fixture;
    REQUIRE(fixture.commands->copy(fixture.open()));
    const auto copied = ConvTest::state(fixture.effect());
    const auto copiedGraphic = fixture.effect().graphicProduct();
    const auto expectedImpulse = floatBytes(copiedGraphic->impulse());
    const auto expectedMagnitudes = floatBytes(copiedGraphic->magnitudes());
    const auto expectedAudio = PresetJson::property(copied, "audioFiltered");
    REQUIRE(fixture.chooser->replace(fixture.open(), fixture.read("brickwall")));
    fixture.drainAudio();
    const auto accepted = ConvTest::state(fixture.effect());
    const auto acceptedGraphic = fixture.effect().graphicProduct();
    const auto acceptedProduct = fixture.effect().renderProduct();
    const auto acceptedRaw = samples(acceptedProduct.waveY());
    REQUIRE_FALSE(equal(PresetJson::property(accepted, "audioFiltered"), expectedAudio));
    const auto guideFills = fixture.engine.guideRuntime().preparationCount();
    std::vector<std::string> order;
    Chooser::Callbacks callbacks;
    callbacks.before = [&](const auto&, const Mesh&, bool retainVertices) {
        order.emplace_back("Before");
        REQUIRE_FALSE(retainVertices);
        REQUIRE_FALSE(rasterizePending(fixture));
        return true;
    };
    callbacks.written = [&](const auto&, const Mesh&) { order.emplace_back("Written"); };
    callbacks.selection = [&](const auto&, const Mesh&) {
        order.emplace_back("Selection");
        REQUIRE(fixture.effect().graphicProduct() == acceptedGraphic);
        const auto currentRaw = fixture.effect().renderProduct();
        REQUIRE(samples(currentRaw.waveY()) == acceptedRaw);
        REQUIRE_FALSE(rasterizePending(fixture));
    };
    callbacks.finished = [&] {
        order.emplace_back("Finished");
        REQUIRE(equal(floatBytes(fixture.effect().graphicProduct()->impulse()), expectedImpulse));
        REQUIRE(rasterizePending(fixture));
    };
    callbacks.prepared = [&](const auto& result, const Mesh&) {
        order.emplace_back("Prepared");
        REQUIRE(result.bindingPrepared);
        REQUIRE(result.sourceIrRequested);
        REQUIRE(result.originalMarkEdited);
    };
    auto* storage = fixture.durable();
    const auto result = fixture.commands->paste(fixture.open(), callbacks);
    REQUIRE(result);
    REQUIRE(fixture.durable() == storage);
    REQUIRE(order == std::vector<std::string> { "Before", "Written", "Selection", "Finished", "Prepared" });
    REQUIRE(equal(floatBytes(fixture.effect().graphicProduct()->magnitudes()), expectedMagnitudes));
    REQUIRE(equal(PresetJson::property(ConvTest::state(fixture.effect()), "audioFiltered"),
                  PresetJson::property(accepted, "audioFiltered")));
    fixture.effect().updateGraphicConvState(blockSize, false);
    REQUIRE(rasterizePending(fixture));
    fixture.drainAudio();
    REQUIRE_FALSE(rasterizePending(fixture));
    REQUIRE(equal(PresetJson::property(ConvTest::state(fixture.effect()), "audioFiltered"), expectedAudio));
    REQUIRE(fixture.rawWork.updates == 0);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guideFills);
}

TEST_CASE("Disabled imported IR keeps its resource through legal empty and superseding display previews",
          "[cycle][ir-mesh-chooser-session][preview][imported-wave]") {
    Fixture fixture(false);
    const auto file = IrModellerTestSupport::writeShortImpulseWave();
    REQUIRE(fixture.effect().loadWaveFile(file.getFullPathName()) == 0);
    fixture.effect().updateDspSync();
    fixture.drainAudio();
    const auto imported = ConvTest::state(fixture.effect());
    const auto impulse = floatBytes(fixture.effect().graphicProduct()->impulse());
    const auto guideFills = fixture.engine.guideRuntime().preparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    Chooser::OwnedMesh empty(new Mesh());
    const auto token = fixture.open();
    const auto target = fixture.library().currentLayerTarget(group);
    REQUIRE(fixture.chooser->preview(token, empty.get()));
    REQUIRE(fixture.effect().usesMesh(empty.get()));
    REQUIRE(fixture.graphic.prepareRaw(target));
    REQUIRE_FALSE(fixture.effect().renderProduct().isSampleable());
    requireImportedWave(imported, fixture.effect());
    const auto stale = fixture.chooser->leave(token);
    auto* newer = fixture.catalog.preview(fixture.entry("blip-short"));
    REQUIRE(fixture.chooser->preview(token, newer));
    REQUIRE_FALSE(fixture.chooser->revert(stale));
    REQUIRE(fixture.graphic.prepareRaw(target));
    REQUIRE(fixture.effect().usesMesh(newer));
    const auto displayed = fixture.effect().renderProduct();
    const auto displayedSamples = samples(displayed.waveY());
    REQUIRE(displayed.isSampleable());
    REQUIRE_FALSE(displayedSamples.empty());
    REQUIRE(equal(floatBytes(fixture.effect().graphicProduct()->impulse()), impulse));
    requireImportedWave(imported, fixture.effect());
    REQUIRE(rasterizePending(fixture));
    fixture.drainAudio();
    REQUIRE_FALSE(rasterizePending(fixture));
    REQUIRE_FALSE(fixture.effect().isEnabled());
    REQUIRE(fixture.chooser->cancel(token));
    REQUIRE(fixture.effect().usesMesh(fixture.durable()));
    REQUIRE(fixture.graphic.prepareRaw(target));
    fixture.catalog.clear();
    REQUIRE(samples(displayed.waveY()) == displayedSamples);
    requireImportedWave(imported, fixture.effect());
    fixture.drainAudio();
    REQUIRE(equal(PresetJson::property(ConvTest::state(fixture.effect()), "audioFiltered"),
                  PresetJson::property(imported, "audioFiltered")));
    REQUIRE(fixture.rawWork.updates == 3);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guideFills);
    requireNoCopies(copies);
}

TEST_CASE("IR Paste rejects Before refusal successor retirement and owner destruction without a write",
          "[cycle][ir-mesh-chooser-session][retirement][before]") {
    Fixture fixture;
    REQUIRE(fixture.commands->copy(fixture.open()));
    REQUIRE(fixture.chooser->replace(fixture.open(), fixture.read("brickwall")));
    fixture.drainAudio();
    enum class Retirement { Refuse, Successor, Destroy };
    auto retirement = Retirement::Refuse;
    SECTION("Before refuses") {}
    SECTION("Before opens and closes a same-target successor") {
        retirement = Retirement::Successor;
    }
    SECTION("Before destroys the chooser and commands") {
        retirement = Retirement::Destroy;
    }
    const auto token = fixture.open();
    const auto target = fixture.library().currentLayerTarget(group);
    auto* durable = fixture.durable();
    const auto identities = durable->getVerts();
    const auto initial = coordinates(*durable);
    const auto graphic = fixture.effect().graphicProduct();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guideFills = fixture.engine.guideRuntime().preparationCount();
    std::vector<std::string> order;
    Chooser::Callbacks callbacks;
    callbacks.before = [&](const auto& current, const Mesh& mesh, bool retainVertices) {
        order.emplace_back("Before");
        REQUIRE(fixture.library().isCurrentLayerTarget(current));
        REQUIRE(&mesh == durable);
        REQUIRE_FALSE(retainVertices);
        if (retirement == Retirement::Destroy) {
            fixture.commands.reset();
            fixture.chooser.reset();
        } else if (retirement == Retirement::Successor) {
            const auto successor = fixture.open();
            REQUIRE(successor != 0);
            REQUIRE(successor != token);
            REQUIRE(fixture.chooser->cancel(successor));
        }
        return retirement != Retirement::Refuse;
    };
    callbacks.written = [&](const auto&, const Mesh&) { order.emplace_back("Written"); };
    callbacks.selection = [&](const auto&, const Mesh&) { order.emplace_back("Selection"); };
    callbacks.prepared = [&](const auto&, const Mesh&) { order.emplace_back("Prepared"); };
    callbacks.finished = [&] { order.emplace_back("Finished"); };
    const auto result = fixture.commands->paste(token, callbacks);
    REQUIRE_FALSE(result);
    REQUIRE(order == std::vector<std::string> { "Before", "Finished" });
    REQUIRE(fixture.durable() == durable);
    REQUIRE(fixture.library().isCurrentLayerTarget(target));
    REQUIRE(durable->getVerts() == identities);
    REQUIRE(coordinates(*durable) == initial);
    REQUIRE(fixture.effect().graphicProduct() == graphic);
    REQUIRE_FALSE(rasterizePending(fixture));
    REQUIRE(fixture.rawWork.updates == 0);
    REQUIRE(fixture.engine.guideRuntime().preparationCount() == guideFills);
    requireNoCopies(copies);
}
