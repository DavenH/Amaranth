#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <memory>
#include <thread>

#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Vertex.h>
#include <Design/Updating/Updater.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "../CycleTour.h"
#include "../../Audio/SynthAudioSource.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/IrModellerUI.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    void initialiseMesh(SingletonRepo& repo, IrModeller& effect) {
        // Device suppression leaves AudioHub at its bootstrap size 1, not our processing size.
        effect.bufferSizeChanged(128);
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto* mesh = library.getCurrentMesh(LayerGroups::GroupIrModeller);
        MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupIrModeller, mesh);
        effect.setMeshAndUpdate(mesh);
        REQUIRE(effect.parameters().readJSON(effect.parameters().writeJSON()));
    }

    double savedKnob(const juce::var& state, int index) {
        const auto knobs = PresetJson::property(state, "knobs");
        REQUIRE(knobs.getArray() != nullptr);
        return double(knobs.getArray()->getReference(index));
    }

    Updater::Node& registeredRasterizerNode(SingletonRepo& repo, IrModeller& effect) {
        Updater::Node* result = nullptr;
        for (auto* node : repo.get<Updater>("Updater").getGraph().getHeadNodes()) {
            if (node->getDebugName() == "irst") {
                result = node;
            }
        }
        REQUIRE(result != nullptr);
        REQUIRE(result->getTarget() == &effect.rasterizerUpdates());
        return *result;
    }
}

TEST_CASE("Original inline IR controls delegate before deferred display and immediate registry save",
          "[cycle][ir-modeller-runtime][integration][commands][persistence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    initialiseMesh(repo, effect);
    panel.setEffectEnabled(true);
    auto& group = panel.getParamGroup();
    auto* gain = group.getKnob<juce::Slider>(IrModeller::Postamp);
    REQUIRE(gain != nullptr);
    const double beforeDisplay = gain->getValue();
    group.setKnobValue(IrModeller::Postamp, 0.3, false, true);
    REQUIRE(gain->getValue() == beforeDisplay);
    REQUIRE(effect.parameters().parameterValue(IrModeller::Postamp) == 0.3);
    const auto registry = repo.get<CycleEffectsDocument>("CycleEffectsDocument").writeJSON();
    REQUIRE(savedKnob(PresetJson::property(registry, "ImpulseModeller"), IrModeller::Postamp) == 0.3);
    effect.setParameter(IrModeller::Postamp, 0.7);
    effect.setParameter(IrModeller::Highpass, 0.4);
    REQUIRE(savedKnob(panel.writeJSON(), IrModeller::Postamp) == 0.7);
    REQUIRE(savedKnob(panel.writeJSON(), IrModeller::Highpass) == 0.4);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(gain->getValue() == 0.7);
    gain->setValue(0.35, juce::sendNotificationSync);
    REQUIRE(effect.parameters().commandValue(IrModeller::Postamp) == 0.35);
    gain->setValue(0.65, juce::sendNotificationSync);
    REQUIRE(effect.parameters().commandValue(IrModeller::Postamp) == 0.65);
    panel.refreshParameterDisplays();
    REQUIRE(group.getKnob<juce::Slider>(IrModeller::Highpass)->getValue() == 0.4);
    REQUIRE(panel.getEffectRasterizer() == &effect.rasterizer());
}

TEST_CASE("Attaching IR presentation borrows prepared products without commands or DSP default application",
          "[cycle][ir-modeller-runtime][integration][lifetime]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    initialiseMesh(repo, effect);
    REQUIRE(effect.parameters().readJSON(juce::JSON::parse(
            R"({"enabled":true,"knobs":[0.3,0.7,0.4]})")));
    effect.updateParametersToTarget();
    const auto before = effect.parameters().writeJSON();
    const auto revision = effect.parameters().snapshot().revision;
    const auto dsp = ConvTest::state(effect);
    const auto render = effect.renderProduct();
    const auto graphic = effect.graphicProduct();
    IrModellerUI attached(&repo);
    attached.init();
    REQUIRE(attached.getEffectRasterizer() == &effect.rasterizer());
    REQUIRE(attached.isEffectEnabled());
    auto& group = attached.getParamGroup();
    REQUIRE(group.getKnob<juce::Slider>(IrModeller::Length)->getValue() == 0.3);
    REQUIRE(group.getKnob<juce::Slider>(IrModeller::Postamp)->getValue() == 0.7);
    REQUIRE(group.getKnob<juce::Slider>(IrModeller::Highpass)->getValue() == 0.4);
    REQUIRE(juce::JSON::toString(attached.writeJSON()) == juce::JSON::toString(before));
    REQUIRE(effect.parameters().snapshot().revision == revision);
    REQUIRE(juce::JSON::toString(ConvTest::state(effect)) == juce::JSON::toString(dsp));
    const auto after = effect.renderProduct();
    REQUIRE(after.waveY().get() == render.waveY().get());
    REQUIRE(effect.graphicProduct() == graphic);
    attached.deactivateContext();
}

TEST_CASE("IR presentation consumes effective selections and detaches before later library mutations",
          "[cycle][ir-modeller-runtime][integration][lifetime][subscription]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    initialiseMesh(repo, effect);
    const auto revision = effect.parameters().snapshot().revision;
    for (int iteration = 0; iteration < 2; ++iteration) {
        auto attached = std::make_unique<IrModellerUI>(&repo);
        attached->init();
        attached->deactivateContext();
        attached.reset();
        library.addLayer(LayerGroups::GroupIrModeller);
        const int index = library.getLayerGroup(LayerGroups::GroupIrModeller).size() - 1;
        auto* selected = library.getMesh(LayerGroups::GroupIrModeller, index);
        selected->deepCopy(library.getMesh(LayerGroups::GroupIrModeller, 0));
        selected->getVerts()[4]->values[Vertex::Amp] = iteration == 0 ? 0.3f : 0.7f;
        library.setCurrentIndex(LayerGroups::GroupIrModeller, index);
        const auto prepared = effect.graphicProduct();
        repo.get<IrModellerUI>("IrModellerUI").effectiveMeshChanged(LayerGroups::GroupIrModeller, selected);
        REQUIRE(effect.graphicProduct() == prepared);
        library.beginPreviewMesh(LayerGroups::GroupIrModeller,
                                 library.getMesh(LayerGroups::GroupIrModeller, 0));
        library.endPreviewMesh(LayerGroups::GroupIrModeller);
        REQUIRE(effect.renderProduct().isSampleable());
        REQUIRE(effect.parameters().snapshot().revision == revision);
    }
}

TEST_CASE("An IR view can release its subscription after its observed library is destroyed",
          "[cycle][ir-modeller-runtime][integration][lifetime][subscription]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& original = repo.get<MeshLibrary>("MeshLibrary");
    auto& effect = repo.get<IrModeller>("IrModeller");
    initialiseMesh(repo, effect);
    auto replacement = std::make_unique<MeshLibrary>(&repo);
    REQUIRE(replacement->readJSON(original.writeJSON()));
    ScopedLambda binding([&] { repo.addExternal(replacement.get()); },
                         [&] { repo.addExternal(&original); });
    auto attached = std::make_unique<IrModellerUI>(&repo);
    attached->init();
    attached->deactivateContext();
    replacement.reset();
    repo.addExternal(&original);
    attached.reset();
    original.addLayer(LayerGroups::GroupIrModeller);
    original.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
    REQUIRE_FALSE(effect.renderProduct().isSampleable());
    original.setCurrentIndex(LayerGroups::GroupIrModeller, 0);
    REQUIRE(effect.renderProduct().isSampleable());
}

TEST_CASE("IR direct file import delegates state and retains wave products through unload consumption",
          "[cycle][ir-modeller-runtime][integration][wave][resources]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    initialiseMesh(repo, effect);
    IrModellerTestSupport::KnownWaves files;
    auto* stableDecoder = &effect.getWrapper();
    REQUIRE(effect.loadWaveSource(files.stereo.getFullPathName()) == 0);
    REQUIRE_FALSE(effect.isWavLoaded());
    panel.loadWaveFile();
    REQUIRE(&effect.getWrapper() == stableDecoder);
    REQUIRE(effect.isWavLoaded());
    REQUIRE(effect.isUsingWave());
    const auto retained = effect.waveProduct();
    REQUIRE(retained != nullptr);
    REQUIRE(retained->samples().size() == effect.getWrapper().audio.left.size());
    REQUIRE(PresetJson::stringProperty(panel.writeJSON(), "wavePath") == files.stereo.getFullPathName());
    auto* remove = dynamic_cast<juce::Button*>(panel.getComponent(CycleTour::TargImpUnloadWav));
    REQUIRE(remove != nullptr);
    panel.buttonClicked(remove);
    REQUIRE(effect.isWavLoaded());
    REQUIRE(effect.waveProduct() == retained);
    juce::AudioSampleBuffer audio(2, 128);
    audio.clear();
    effect.process(audio);
    REQUIRE(PresetJson::intProperty(ConvTest::state(effect), "audioBlockSize") == audio.getNumSamples());
    REQUIRE_FALSE(effect.isWavLoaded());
    REQUIRE(effect.waveProduct() == nullptr);
    REQUIRE(retained->samples().normL2() > 0.f);
    REQUIRE(&effect.getWrapper() == stableDecoder);
}

TEST_CASE("Registered updater and borrowed virtual IR writers gate the full original FX publication",
          "[cycle][ir-modeller-runtime][integration][concurrency][rasterizer-gate]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& audioLock = repo.get<SynthAudioSource>("SynthAudioSource").getLock();
    initialiseMesh(repo, effect);
    auto& node = registeredRasterizerNode(repo, effect);
    std::function<void()> write = [&] { node.executeUpdate(Update); };
    SECTION("CycleUpdater registered FX node") {
    }
    SECTION("Interactor rasterizer dispatch") {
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
    auto* mesh = library.getCurrentMesh(LayerGroups::GroupIrModeller);
    for (float amplitude : { 0.7f, 0.3f }) {
        effect.updateDspSync();
        const auto before = effect.renderProduct();
        const auto prepared = effect.graphicProduct();
        REQUIRE(prepared != nullptr);
        juce::WaitableEvent started;
        juce::WaitableEvent completed;
        juce::WaitableEvent readCompleted;
        Rasterization::SnapshotView whileBlocked;
        audioLock.enter();
        mesh->getVerts()[4]->values[Vertex::Amp] = amplitude;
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
        REQUIRE(effect.graphicProduct() == prepared);
        effect.updateDspSync();
        REQUIRE(effect.graphicProduct() != prepared);
    }
}

TEST_CASE("Registered IR FX update types retain their existing no-extra-preparation cadence",
          "[cycle][ir-modeller-runtime][integration][rasterizer-gate][cadence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    initialiseMesh(repo, effect);
    auto& node = registeredRasterizerNode(repo, effect);
    const auto before = effect.renderProduct();
    const auto prepared = effect.graphicProduct();
    for (UpdateType type : { Null, ReduceDetail, RestoreDetail, Repaint }) {
        node.executeUpdate(type);
        const auto unchanged = effect.renderProduct();
        REQUIRE(unchanged.waveY().get() == before.waveY().get());
        REQUIRE(effect.graphicProduct() == prepared);
    }
    node.executeUpdate(Update);
    const auto updated = effect.renderProduct();
    REQUIRE(updated.waveY().get() != before.waveY().get());
    REQUIRE(effect.graphicProduct() == prepared);
}
