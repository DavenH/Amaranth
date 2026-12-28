#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <memory>
#include <thread>

#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>
#include <Design/Updating/Updater.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../MeshDefaults.h"
#include "../../Audio/Effects/WaveShaper.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/SynthAudioSource.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/WaveshaperUI.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    double savedKnob(const juce::var& state, int index) {
        const auto knobs = PresetJson::property(state, "knobs");
        REQUIRE(knobs.getArray() != nullptr);
        return double(knobs.getArray()->getReference(index));
    }

    void initialiseMesh(SingletonRepo& repo, Waveshaper& effect) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto* mesh = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
        MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupWaveshaper, mesh);
        effect.setMeshAndUpdate(mesh);
    }

    Updater::Node& registeredRasterizerNode(SingletonRepo& repo, Waveshaper& effect) {
        Updater::Node* result = nullptr;
        for (auto* node : repo.get<Updater>("Updater").getGraph().getHeadNodes()) {
            if (node->getDebugName() == "wrst") {
                result = node;
            }
        }
        REQUIRE(result != nullptr);
        REQUIRE(result->getTarget() == &effect.rasterizerUpdates());
        return *result;
    }
}

TEST_CASE("Original Waveshaper controls delegate immediately before deferred display and registry save",
          "[cycle][waveshaper-runtime][integration][commands][persistence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    auto& panel = repo.get<WaveshaperUI>("WaveshaperUI");
    initialiseMesh(repo, effect);
    panel.setEffectEnabled(true);
    auto& group = panel.getParamGroup();
    auto* preamp = group.getKnob<juce::Slider>(Waveshaper::Preamp);
    REQUIRE(preamp != nullptr);
    const double beforeDisplay = preamp->getValue();
    group.setKnobValue(Waveshaper::Preamp, 0.3, false, true);
    REQUIRE(preamp->getValue() == beforeDisplay);
    REQUIRE(effect.parameters().parameterValue(Waveshaper::Preamp) == 0.3);
    const auto registry = repo.get<CycleEffectsDocument>("CycleEffectsDocument").writeJSON();
    REQUIRE(savedKnob(PresetJson::property(registry, "Waveshaper"), Waveshaper::Preamp) == 0.3);
    effect.paramChanged(Waveshaper::Preamp, 0.7, true);
    effect.paramChanged(Waveshaper::Postamp, 0.4, true);
    REQUIRE(savedKnob(panel.writeJSON(), Waveshaper::Preamp) == 0.7);
    REQUIRE(savedKnob(panel.writeJSON(), Waveshaper::Postamp) == 0.4);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(preamp->getValue() == 0.7);
    REQUIRE(group.getKnobValue(Waveshaper::Preamp) == 0.7);
    panel.refreshParameterDisplays();
    REQUIRE(group.getKnob<juce::Slider>(Waveshaper::Postamp)->getValue() == 0.4);
    REQUIRE(panel.getEffectRasterizer() == &effect.rasterizer());
}

TEST_CASE("Attaching Waveshaper presentation borrows engine products without publishing defaults",
          "[cycle][waveshaper-runtime][integration][lifetime]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    initialiseMesh(repo, effect);
    REQUIRE(effect.parameters().readJSON(juce::JSON::parse(
            R"({"enabled":true,"oversampleFactor":4,"knobs":[0.7,0.3]})")));
    effect.updateParametersToTarget();
    const auto before = effect.parameters().writeJSON();
    const auto revision = effect.parameters().revision();
    const auto render = effect.renderProduct();
    float transfer = 0.75f;
    effect.linInterpTable(transfer);
    WaveshaperUI attached(&repo);
    attached.init();
    REQUIRE(attached.getEffectRasterizer() == &effect.rasterizer());
    REQUIRE(attached.isEffectEnabled());
    auto& group = attached.getParamGroup();
    REQUIRE(group.getKnob<juce::Slider>(Waveshaper::Preamp)->getValue() == 0.7);
    REQUIRE(group.getKnob<juce::Slider>(Waveshaper::Postamp)->getValue() == 0.3);
    auto* box = dynamic_cast<juce::ComboBox*>(attached.getComponent(CycleTour::TargWaveshaperOvsp));
    REQUIRE(box != nullptr);
    REQUIRE(box->getSelectedId() == 3);
    REQUIRE(juce::JSON::toString(attached.writeJSON()) == juce::JSON::toString(before));
    REQUIRE(effect.parameters().revision() == revision);
    float after = 0.75f;
    effect.linInterpTable(after);
    REQUIRE(after == transfer);
    const auto afterAttach = effect.renderProduct();
    REQUIRE(afterAttach.waveY().get() == render.waveY().get());
}

TEST_CASE("Effective Waveshaper selection is prepared once by the engine listener not its view",
          "[cycle][waveshaper-runtime][integration][resources][guides]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    initialiseMesh(repo, effect);
    auto* provider = repo.getGuideCurveProviderPtr();
    REQUIRE(provider == &guides);
    const auto guidePreparations = guides.preparationCount();
    const auto meshDecodes = Mesh::getJsonReadCount();
    const auto revision = effect.parameters().revision();
    const auto original = effect.renderProduct();
    library.addLayer(LayerGroups::GroupWaveshaper);
    auto* second = library.getMesh(LayerGroups::GroupWaveshaper, 1);
    second->deepCopy(library.getMesh(LayerGroups::GroupWaveshaper, 0));
    second->getVerts()[1]->values[Vertex::Amp] = 0.7f;
    library.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
    const auto selected = effect.renderProduct();
    REQUIRE(selected.isSampleable());
    REQUIRE(selected.waveY().size() > 0);
    const auto* published = selected.waveY().get();
    repo.get<WaveshaperUI>("WaveshaperUI").effectiveMeshChanged(LayerGroups::GroupWaveshaper, second);
    const auto afterPresentation = effect.renderProduct();
    REQUIRE(afterPresentation.waveY().get() == published);
    library.beginPreviewMesh(LayerGroups::GroupWaveshaper, library.getMesh(LayerGroups::GroupWaveshaper, 0));
    library.endPreviewMesh(LayerGroups::GroupWaveshaper);
    REQUIRE(effect.renderProduct().isSampleable());
    REQUIRE(effect.parameters().revision() == revision);
    REQUIRE(repo.getGuideCurveProviderPtr() == provider);
    REQUIRE(guides.preparationCount() == guidePreparations);
    REQUIRE(Mesh::getJsonReadCount() == meshDecodes);
    REQUIRE(original.waveY().size() > 0);
}

TEST_CASE("Destroyed Waveshaper views no longer receive later effective-mesh notifications",
          "[cycle][waveshaper-runtime][integration][lifetime][subscription]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    initialiseMesh(repo, effect);
    const auto state = effect.parameters().writeJSON();
    for (int iteration = 0; iteration < 2; ++iteration) {
        auto attached = std::make_unique<WaveshaperUI>(&repo);
        attached->init();
        attached->deactivateContext();
        attached.reset();
        library.addLayer(LayerGroups::GroupWaveshaper);
        const int index = library.getLayerGroup(LayerGroups::GroupWaveshaper).size() - 1;
        auto* selected = library.getMesh(LayerGroups::GroupWaveshaper, index);
        selected->deepCopy(library.getMesh(LayerGroups::GroupWaveshaper, 0));
        selected->getVerts()[1]->values[Vertex::Amp] = iteration == 0 ? 0.3f : 0.7f;
        library.setCurrentIndex(LayerGroups::GroupWaveshaper, index);
        library.beginPreviewMesh(LayerGroups::GroupWaveshaper,
                                 library.getMesh(LayerGroups::GroupWaveshaper, 0));
        library.endPreviewMesh(LayerGroups::GroupWaveshaper);
        REQUIRE(effect.renderProduct().isSampleable());
        REQUIRE(library.getEffectiveMesh(LayerGroups::GroupWaveshaper) == selected);
        REQUIRE(juce::JSON::toString(effect.parameters().writeJSON()) == juce::JSON::toString(state));
    }
}

TEST_CASE("A Waveshaper view may release its subscription after the observed library is destroyed",
          "[cycle][waveshaper-runtime][integration][lifetime][subscription]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& original = repo.get<MeshLibrary>("MeshLibrary");
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    initialiseMesh(repo, effect);
    auto replacement = std::make_unique<MeshLibrary>(&repo);
    REQUIRE(replacement->readJSON(original.writeJSON()));
    ScopedLambda binding([&] { repo.addExternal(replacement.get()); },
                         [&] { repo.addExternal(&original); });
    auto attached = std::make_unique<WaveshaperUI>(&repo);
    attached->init();
    attached->deactivateContext();
    replacement.reset();
    repo.addExternal(&original);
    attached.reset();
    original.addLayer(LayerGroups::GroupWaveshaper);
    original.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
    REQUIRE_FALSE(effect.renderProduct().isSampleable());
    original.setCurrentIndex(LayerGroups::GroupWaveshaper, 0);
    REQUIRE(effect.renderProduct().isSampleable());
}

TEST_CASE("Registered updater and Interactor FX writers hold the engine gate for the complete publication",
          "[cycle][waveshaper-runtime][integration][concurrency][rasterizer-gate]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    auto& panel = repo.get<WaveshaperUI>("WaveshaperUI");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& audioLock = repo.get<SynthAudioSource>("SynthAudioSource").getLock();
    initialiseMesh(repo, effect);
    effect.setEnabled(true);
    auto& node = registeredRasterizerNode(repo, effect);
    std::function<void()> write = [&] { node.executeUpdate(Update); };
    SECTION("CycleUpdater registered FX node") {
    }
    SECTION("Interactor borrowed rasterizer dispatch") {
        write = [&] { panel.performRasterizerUpdate(Update); };
    }
    SECTION("Borrowed virtual geometry writer") {
        write = [&] { panel.getEffectRasterizer()->updateGeometry(); };
    }
    SECTION("Borrowed virtual waveform writer") {
        write = [&] { panel.getEffectRasterizer()->updateWaveform(); };
    }
    SECTION("Borrowed virtual reset writer") {
        write = [&] { panel.getEffectRasterizer()->reset(); };
    }
    auto* mesh = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
    for (float amplitude : { 0.7f, 0.3f }) {
        const auto before = effect.renderProduct();
        float transferBefore = 0.75f;
        effect.linInterpTable(transferBefore);
        juce::WaitableEvent started;
        juce::WaitableEvent completed;
        juce::WaitableEvent readCompleted;
        Rasterization::SnapshotView whileBlocked;
        audioLock.enter();
        mesh->getVerts()[1]->values[Vertex::Amp] = amplitude;
        std::thread writer([&] {
            started.signal();
            write();
            completed.signal();
        });
        const bool entered = started.wait(2000);
        const bool finishedWhileHeld = completed.wait(100);
        std::thread reader([&] {
            whileBlocked = effect.renderProduct();
            readCompleted.signal();
        });
        // A blocked writer must not acquire resourceMutex before the audio gate.
        const bool readerProgressed = readCompleted.wait(2000);
        audioLock.exit();
        writer.join();
        reader.join();
        REQUIRE(entered);
        REQUIRE_FALSE(finishedWhileHeld);
        REQUIRE(readerProgressed);
        REQUIRE(whileBlocked.waveY().get() == before.waveY().get());
        const auto after = effect.renderProduct();
        REQUIRE(after.waveY().get() != before.waveY().get());
        float transferAfter = 0.75f;
        effect.linInterpTable(transferAfter);
        // A raw FX update publishes its render product, not the DSP transfer table.
        REQUIRE(transferAfter == transferBefore);
        effect.updateDspSync();
        float refreshed = 0.75f;
        effect.linInterpTable(refreshed);
        REQUIRE(refreshed != transferBefore);
    }
}

TEST_CASE("Registered Waveshaper FX update types retain their original publication cadence",
          "[cycle][waveshaper-runtime][integration][rasterizer-gate][cadence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<Waveshaper>("Waveshaper");
    initialiseMesh(repo, effect);
    auto& node = registeredRasterizerNode(repo, effect);
    const auto before = effect.renderProduct();
    for (UpdateType type : { Null, ReduceDetail, RestoreDetail, Repaint }) {
        node.executeUpdate(type);
        const auto unchanged = effect.renderProduct();
        REQUIRE(unchanged.waveY().get() == before.waveY().get());
    }
    node.executeUpdate(Update);
    const auto updated = effect.renderProduct();
    REQUIRE(updated.waveY().get() != before.waveY().get());
}
