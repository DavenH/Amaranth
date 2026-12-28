#include <catch2/catch_test_macros.hpp>

#include <thread>

#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>
#include <UI/IConsole.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "../Dialogs.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/Effects/IrModellerUI.h"

bool ConvTest::scaleUpdatePending(const IrModellerUI& panel) {
    return panel.pendingScaleUpdate;
}

void ConvTest::clearPendingScaleUpdate(IrModellerUI& panel) {
    panel.pendingScaleUpdate = false;
}

void ConvTest::configureSampleAxisTicks(IrModellerUI& panel) {
    panel.vertMajorLines.resize(3);
    panel.vertMajorLines[0] = CycleDsp::irDomainPadding;
    panel.vertMajorLines[1] = CycleDsp::irSampleDomainPosition(0.5f);
    panel.vertMajorLines[2] = 1.f;
}

juce::Image ConvTest::createScaleImage(IrModellerUI& panel) {
    panel.createScales();
    return panel.scalesImage;
}

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    void initialiseMesh(SingletonRepo& repo, IrModeller& effect, IrModellerUI& panel) {
        effect.bufferSizeChanged(128);
        auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getCurrentMesh(LayerGroups::GroupIrModeller);
        MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupIrModeller, mesh);
        effect.setMeshAndUpdate(mesh);
        REQUIRE(panel.readJSON(panel.writeJSON()));
    }

    juce::MemoryBlock scalePixels(const juce::Image& image) {
        juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
        juce::MemoryBlock result;
        for (int row = 0; row < pixels.height; ++row) {
            result.append(pixels.getLinePointer(row),
                          static_cast<size_t>(pixels.width) * static_cast<size_t>(pixels.pixelStride));
        }
        return result;
    }

    class CoordinateConsole : public IConsole {
    public:
        explicit CoordinateConsole(SingletonRepo* repo) : IConsole(repo, "IrCoordinateObserver") {
        }

        void write(const juce::String& value, int) override { message = value; }
        void setKeys(const juce::String&) override {
        }
        void setMouseUsage(const MouseUsage&) override {
        }
        void reset() override { message.clear(); }

        juce::String message;
    };
}

TEST_CASE("Real IR dialog callbacks gate decoding before the direct or modelled UI handoff",
          "[cycle][ir-modeller-runtime][integration][wave][concurrency][dialog]") {
    for (bool injectedLoader : { false, true }) {
        for (auto action : { Dialogs::LoadIRWave, Dialogs::ModelIRWave }) {
            INFO("injected loader=" << injectedLoader << " post action=" << int(action));
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            auto& effect = repo.get<IrModeller>("IrModeller");
            auto& panel = repo.get<IrModellerUI>("IrModellerUI");
            auto& dialogs = repo.get<Dialogs>("Dialogs");
            auto& audioLock = repo.get<SynthAudioSource>("SynthAudioSource").getLock();
            initialiseMesh(repo, effect, panel);
            IrModellerTestSupport::KnownWaves files;
            const auto before = effect.parameters().snapshot();
            auto* stableDecoder = &effect.getWrapper();
            const auto* storageBefore = stableDecoder->audio.left.get();
            const int samplesBefore = stableDecoder->audio.left.size();
            const float* storageWhileHeld {};
            int samplesWhileHeld {};
            juce::WaitableEvent held;
            juce::WaitableEvent decodeStarted;
            juce::WaitableEvent completed;
            bool sawDecodeStart {};
            bool finishedWhileHeld {};
            IrModellerState::Snapshot whileHeld;
            IrModellerState::Snapshot afterDecode;
            bool loadedBeforeHandoff {};
            bool usingWaveBeforeHandoff {};
            int decodedSamples {};
            Dialogs::WaveSourceLoader loader = [&](const juce::String& path) {
                decodeStarted.signal();
                const int result = effect.loadWaveSource(path);
                afterDecode = effect.parameters().snapshot();
                loadedBeforeHandoff = effect.isWavLoaded();
                usingWaveBeforeHandoff = effect.isUsingWave();
                decodedSamples = effect.getWrapper().audio.left.size();
                return result;
            };
            Dialogs::WaveOpenData data(&dialogs, std::move(loader), DialogActions::LoadImpulse, action);
            if (!injectedLoader) {
                // Exercise the unchanged CycleTour construction path, not just an injected test callback.
                data = Dialogs::WaveOpenData(&dialogs, stableDecoder, DialogActions::LoadImpulse, action);
            }
            data.audioFile = files.mono;
            std::thread audioOwner([&] {
                const juce::ScopedLock audio(audioLock);
                held.signal();
                sawDecodeStart = decodeStarted.wait(2000);
                finishedWhileHeld = completed.wait(100);
                // A later path setter also takes audioLock; completion alone cannot prove decode was gated.
                storageWhileHeld = stableDecoder->audio.left.get();
                samplesWhileHeld = stableDecoder->audio.left.size();
                whileHeld = effect.parameters().snapshot();
            });
            const bool gateHeld = held.wait(2000);
            if (!injectedLoader) {
                decodeStarted.signal();
            }
            Dialogs::openWaveCallback(Dialogs::DialogSave, data);
            completed.signal();
            audioOwner.join();
            REQUIRE(gateHeld);
            REQUIRE(sawDecodeStart);
            REQUIRE_FALSE(finishedWhileHeld);
            REQUIRE(storageWhileHeld == storageBefore);
            REQUIRE(samplesWhileHeld == samplesBefore);
            REQUIRE(whileHeld.revision == before.revision);
            REQUIRE(whileHeld.wavePath == before.wavePath);
            if (injectedLoader) {
                REQUIRE(afterDecode.wavePath == files.mono.getFullPathName());
                REQUIRE_FALSE(loadedBeforeHandoff);
                REQUIRE_FALSE(usingWaveBeforeHandoff);
                REQUIRE(decodedSamples == 512);
            }
            REQUIRE(&effect.getWrapper() == stableDecoder);
            REQUIRE(effect.parameters().snapshot().wavePath == files.mono.getFullPathName());
            REQUIRE(effect.isWavLoaded());
            REQUIRE(effect.isUsingWave() == (action == Dialogs::LoadIRWave));
            REQUIRE(effect.waveProduct() != nullptr);
            REQUIRE(effect.waveProduct()->samples().size() >= 64);
        }
    }
}

TEST_CASE("Imported IR sample axes use the raw 64-sample command rather than the minimum slider value",
          "[cycle][ir-modeller-runtime][integration][wave][axis][length]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    initialiseMesh(repo, effect, panel);
    ConvTest::configureSampleAxisTicks(panel);
    ConvTest::clearPendingScaleUpdate(panel);
    const auto file = IrModellerTestSupport::writeShortImpulseWave();
    auto& dialogs = repo.get<Dialogs>("Dialogs");
    Dialogs::WaveOpenData data(&dialogs,
            [&effect](const juce::String& path) { return effect.loadWaveSource(path); },
            DialogActions::LoadImpulse, Dialogs::LoadIRWave);
    data.audioFile = file;
    Dialogs::openWaveCallback(Dialogs::DialogSave, data);
    REQUIRE(ConvTest::scaleUpdatePending(panel));
    REQUIRE(effect.commandedImpulseLength() == 64);
    REQUIRE(effect.parameters().commandValue(IrModeller::Length) == IrModeller::calcKnobValue(64));
    REQUIRE(effect.parameters().parameterValue(IrModeller::Length) == 0.0);
    REQUIRE(panel.getParamGroup().getKnob<juce::Slider>(IrModeller::Length)->getValue() == 0.0);
    const auto shortScale = scalePixels(ConvTest::createScaleImage(panel));
    CoordinateConsole console(&repo);
    IConsole* originalConsole = &repo.getConsole();
    ScopedLambda consoleBinding([&] { repo.setConsole(&console); },
                                [&] { repo.setConsole(originalConsole); });
    panel.state.currentMouse = Vertex2(1.f, 0.75f);
    panel.showCoordinates();
    REQUIRE(console.message.startsWith("smp: 64, "));
    const auto revision = effect.parameters().snapshot().revision;
    ConvTest::clearPendingScaleUpdate(panel);
    panel.refreshParameterDisplays();
    REQUIRE_FALSE(ConvTest::scaleUpdatePending(panel));
    REQUIRE(effect.parameters().snapshot().revision == revision);
    juce::AudioSampleBuffer audio(2, 128);
    audio.clear();
    effect.process(audio);
    REQUIRE(PresetJson::intProperty(ConvTest::state(effect), "audioBlockSize") == audio.getNumSamples());
    REQUIRE(effect.getImpulseLength() == 64);
    effect.setParameter(IrModeller::Length, 0.0);
    panel.refreshParameterDisplays();
    REQUIRE(ConvTest::scaleUpdatePending(panel));
    REQUIRE(effect.commandedImpulseLength() == 128);
    panel.showCoordinates();
    REQUIRE(console.message.startsWith("smp: 128, "));
    REQUIRE(scalePixels(ConvTest::createScaleImage(panel)) != shortScale);
    effect.process(audio);
    REQUIRE(effect.getImpulseLength() == 128);
    ConvTest::clearPendingScaleUpdate(panel);
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(64));
    panel.refreshParameterDisplays();
    REQUIRE(ConvTest::scaleUpdatePending(panel));
    REQUIRE(effect.commandedImpulseLength() == 64);
    REQUIRE(panel.getParamGroup().getKnob<juce::Slider>(IrModeller::Length)->getValue() == 0.0);
    REQUIRE(scalePixels(ConvTest::createScaleImage(panel)) == shortScale);
    panel.showCoordinates();
    REQUIRE(console.message.startsWith("smp: 64, "));
}

TEST_CASE("Cancelled or invalid IR dialog sources do not publish a path or run the post-load handoff",
          "[cycle][ir-modeller-runtime][integration][wave][dialog][failure]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& effect = repo.get<IrModeller>("IrModeller");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    initialiseMesh(repo, effect, panel);
    IrModellerTestSupport::KnownWaves files;
    const auto before = effect.parameters().writeJSON();
    ConvTest::clearPendingScaleUpdate(panel);
    int loads {};
    Dialogs::WaveOpenData data(&repo.get<Dialogs>("Dialogs"),
            [&](const juce::String& path) {
                ++loads;
                return effect.loadWaveSource(path);
            }, DialogActions::LoadImpulse, Dialogs::LoadIRWave);
    data.audioFile = files.invalid;
    Dialogs::openWaveCallback(Dialogs::DialogCancel, data);
    REQUIRE(loads == 0);
    Dialogs::openWaveCallback(Dialogs::DialogSave, data);
    REQUIRE(loads == 1);
    REQUIRE_FALSE(effect.isWavLoaded());
    REQUIRE_FALSE(effect.isUsingWave());
    REQUIRE_FALSE(ConvTest::scaleUpdatePending(panel));
    REQUIRE(juce::JSON::toString(effect.parameters().writeJSON()) == juce::JSON::toString(before));
}
