#include <cstdlib>
#include <exception>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Curve/Curve.h>

#include "Support/PresetPreparationProofTrace.h"
#include "Support/ColdBootstrapState.h"
#include "Support/RealSourceTrace.h"
#include "../FileManager.h"
#include "../Initializer.h"
#include "../MainAppWindow.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Util/CycleEnums.h"

namespace {
    using PresetPreparationProof::Journal;
    using PresetPreparationProof::Observers;
    using juce::File;
    using juce::String;

    class ExistingLogger final : public juce::Logger {
    public:
        ExistingLogger() : previous(juce::Logger::getCurrentLogger()) {
            juce::Logger::setCurrentLogger(this);
        }

        ~ExistingLogger() override {
            juce::Logger::setCurrentLogger(previous);
        }

        void logMessage(const String&) override {
            ++messages;
        }

        int messages {};

    private:
        juce::Logger* previous;
    };

    String environmentValue(const char* name) {
        const char* value = std::getenv(name);
        return value != nullptr ? String::fromUTF8(value) : String();
    }

    File shippedPreset(const char* name) {
        const auto file = File(String(CYCLE_SOURCE_DIR)).getChildFile("content/presets").getChildFile(name);
        REQUIRE(file.existsAsFile());
        return file;
    }

    void requirePrivateUserDirectories() {
        const File runDirectory(environmentValue("AMARANTH_PRESET_PREPARATION_RUN"));
        REQUIRE(runDirectory.isDirectory());
        REQUIRE(File::getSpecialLocation(File::userApplicationDataDirectory).isAChildOf(runDirectory));
        REQUIRE(File::getSpecialLocation(File::userDocumentsDirectory).isAChildOf(runDirectory));
    }

    void setStandaloneWindowGeometry(MainAppWindow& window) {
      #if JUCE_LINUX
        window.setUsingNativeTitleBar(true);
      #endif
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            auto bounds = display->totalArea;
            bounds.setSize(window.getWidth(), window.getHeight());
            bounds.setCentre(display->totalArea.getCentre());
            window.setBounds(bounds);
        }
        REQUIRE(window.getContentComponent() != nullptr);
        REQUIRE(window.getContentComponent()->getWidth() > 0);
        REQUIRE(window.getContentComponent()->getHeight() > 0);
    }

    void requireProductionComposition(SingletonRepo& repo) {
        REQUIRE(repo.shouldSuppressAudioDeviceInit());
        REQUIRE_FALSE(repo.shouldSuppressInitializerInit());
        REQUIRE_FALSE(repo.shouldSuppressSavableAutoRegistration());
        REQUIRE(repo.get<Initializer>("Initializer").getInstanceId() == 1);
        REQUIRE(repo.get<SynthAudioSource>("SynthAudioSource").getVoiceSeedSalt() == 1);
        REQUIRE(repo.get<MeshLibrary>("MeshLibrary").getNumGroups() > LayerGroups::GroupIrModeller);
    }

    void supplyInitialController(SingletonRepo& repo, Journal& journal) {
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        journal.mark("input/initial-cc-begin");
        source.synth.handleController(1, Synthesizer::ModWheel, RealSourceTestSupport::initialModWheel);
        journal.mark("input/initial-cc-defined");
        REQUIRE(source.getLastModLevel() == RealSourceTestSupport::initialModWheel / 127.f);
    }

    void recordAudio(SingletonRepo& repo, Journal& journal) {
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor() == &source);
        source.setRandomSeedForTesting(RealSourceTestSupport::randomSeed);
        struct ClearStageCapture {
            SynthAudioSource& source;
            ~ClearStageCapture() { source.setSpectralStageCaptureForTesting(nullptr); }
        } clearStageCapture { source };
        journal.mark("audio/begin");
        // Reuse the established real processBlock trace, never its copied prepareSource setup.
        // No smoothing settle, effect override, replacement geometry or direct prepareToPlay occurs here.
        journal.snapshot("source-trace", RealSourceTestSupport::renderTrace(repo));
        journal.mark("audio/returned");
    }

    void loadPreset(MainAppWindow& window, Journal& journal, Observers& observers,
                    const char* label, const char* name, bool defaultPreset, bool includeAudio) {
        auto& repo = *window.getSingletonRepo();
        journal.setScope(String("load/") + label);
        const auto file = shippedPreset(name);
        auto& constants = repo.get<AppConstants>("AppConstants");
        const auto input = Document::readPresetJSON(file.getFullPathName(),
                                                  constants.getAppConstant(Constants::DocMagicCode));
        REQUIRE(PresetJson::getObject(input) != nullptr);
        journal.snapshot("input", input);
        const auto expectedName = PresetJson::stringProperty(
                PresetJson::property(PresetJson::property(input, "preset"), "details"), "name");
        REQUIRE(expectedName.isNotEmpty());
        const int started = observers.loadsStarted();
        const int completed = observers.loadsCompleted();
        const auto before = PresetPreparationProof::measure(repo);
        journal.mark(String("load/") + label + "/begin");
        auto& manager = repo.get<FileManager>("FileManager");
        if (defaultPreset) {
            window.openFile(String());
        } else {
            manager.openPreset(file);
        }
        journal.mark(String("load/") + label + "/returned");
        const auto after = PresetPreparationProof::measure(repo);
        journal.snapshot("work-including-observers", PresetPreparationProof::difference(before, after));
        journal.snapshot("returned", PresetPreparationProof::captureState(repo, true));
        REQUIRE(observers.loadsStarted() == started + 1);
        REQUIRE(observers.loadsCompleted() == completed + 1);
        REQUIRE(repo.get<Document>("Document").getDocumentName() == expectedName);
        REQUIRE(File(manager.getCurrentPresetName()) == file);
        REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor()
                == &repo.get<SynthAudioSource>("SynthAudioSource"));
        const auto& settings = repo.get<Settings>("Settings");
        REQUIRE(settings.getGlobalSettingValue(AppSettings::IgnoringMessages) == 0);
        REQUIRE(settings.getGlobalSettingValue(AppSettings::IgnoringEditMessages) == 0);
        REQUIRE(settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) == LayerGroups::GroupVolume);
        if (includeAudio) {
            recordAudio(repo, journal);
        }
    }
}

TEST_CASE("Production preset preparation preserves bootstrap, activation and A B A load boundaries",
          "[.preset-preparation-proof][cycle][preset-preparation-proof][parity]") {
    const char* output = std::getenv("AMARANTH_PRESET_PREPARATION_OUTPUT");
    if (output == nullptr) {
        SKIP("Explicit capture only: use Support/CapturePresetPreparationProof.py after the parent grants the build/run slot");
    }
    REQUIRE(environmentValue("AMARANTH_PRESET_PREPARATION_DEBUGGER") == "1");
    const auto rateText = environmentValue("AMARANTH_PRESET_PREPARATION_RATE");
    REQUIRE((rateText == "44100" || rateText == "48000"));
    const double sampleRate = rateText.getDoubleValue();
    const auto scope = environmentValue("AMARANTH_PRESET_PREPARATION_SCOPE");
    REQUIRE((scope == "model" || scope == "audio"));
    const bool includeAudio = scope == "audio";
    auto entryProfile = environmentValue("AMARANTH_PRESET_PREPARATION_ENTRY_PROFILE");
    if (entryProfile.isEmpty()) {
        entryProfile = "scheduled-startup";
    }
    REQUIRE((entryProfile == "scheduled-startup" || entryProfile == "synchronous-command"));
    const bool synchronousCommand = entryProfile == "synchronous-command";
    Journal journal(File(String::fromUTF8(output)));
    journal.mark("proof/begin");
    journal.event("entry-profile", entryProfile);
    PresetPreparationProof::XlibThreading xlibThreads(journal);
    {
        juce::ScopedJuceInitialiser_GUI events;
        REQUIRE(juce::MessageManager::getInstance()->isThisTheMessageThread());
        requirePrivateUserDirectories();
        // A fresh process preserves real instance-ID/Curve ownership rather than the legacy test harness's lifecycle.
        REQUIRE(Curve::table == nullptr);
        journal.mark("boot/begin");
        auto window = std::make_unique<MainAppWindow>(String());
        journal.mark("boot/returned");
        auto& repo = *window->getSingletonRepo();
        requireProductionComposition(repo);
        journal.snapshot("uncommanded-defaults", PresetPreparationProof::captureState(repo, false));
        supplyInitialController(repo, journal);
        auto& hub = repo.get<AudioHub>("AudioHub");
        // This is the host rate/block notification, before any processor is selected.
        REQUIRE(hub.getAudioSourceProcessor() == nullptr);
        journal.mark("host/prepare-begin");
        hub.prepareToPlay(RealSourceTestSupport::blockSize, sampleRate);
        journal.mark("host/prepare-returned");
        REQUIRE(hub.getAudioSourceProcessor() == nullptr);
        {
            Observers observers(repo, journal);
            if (synchronousCommand) {
                setStandaloneWindowGeometry(*window);
            }
            window->setVisible(true);
            journal.mark("host/showing");
            REQUIRE(window->isShowing());
            REQUIRE(window->getPeer() != nullptr);
            const auto loadSequence = [&]() {
                journal.snapshot("host-ready", PresetPreparationProof::captureState(repo, true));
                loadPreset(*window, journal, observers, "default", "OohAah.cyc", !synchronousCommand, false);
                loadPreset(*window, journal, observers, "A1", "Epiano2.cyc", false, includeAudio);
                loadPreset(*window, journal, observers, "B", "CalmingKeys.cyc", false, includeAudio);
                loadPreset(*window, journal, observers, "A2", "Epiano2.cyc", false, includeAudio);
            };
            if (synchronousCommand) {
                journal.mark("host/synchronous-command-begin");
                loadSequence();
                journal.mark("host/synchronous-command-returned");
            } else {
                bool startupReturned = false;
                std::exception_ptr startupError;
                // AppClass queues startup opening immediately after showing, before dispatching messages.
                REQUIRE(juce::MessageManager::callAsync([&]() {
                    try {
                        journal.mark("host/startup-dispatched");
                        loadSequence();
                    } catch (...) {
                        startupError = std::current_exception();
                    }
                    startupReturned = true;
                }));
                journal.mark("host/startup-queued");
                REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(80));
                REQUIRE(startupReturned);
                if (startupError != nullptr) {
                    std::rethrow_exception(startupError);
                }
                journal.mark("host/dispatched");
            }
            REQUIRE(observers.loadsStarted() == 4);
            REQUIRE(observers.loadsCompleted() == 4);
        }
        journal.setScope("teardown");
        journal.mark("teardown/begin");
        window.reset();
        journal.mark("teardown/returned");
        REQUIRE(Curve::table == nullptr);
    }
    journal.mark("host/gui-teardown-returned");
    journal.setScope("proof");
    journal.mark("proof/complete");
    journal.finish(sampleRate, includeAudio, synchronousCommand ? 0 : 80);
}

TEST_CASE("Actual production cold bootstrap stops before dispatch and activation",
          "[.cold-bootstrap-original][cycle][cold-bootstrap-original]") {
    const auto output = environmentValue("AMARANTH_PRESET_PREPARATION_OUTPUT");
    if (output.isEmpty()) {
        SKIP("Explicit actual MainAppWindow cold capture only");
    }
    REQUIRE(environmentValue("AMARANTH_PRESET_PREPARATION_DEBUGGER") == "1");
    Journal journal { File(output) };
    PresetPreparationProof::XlibThreading xlibThreads(journal);
    {
        juce::ScopedJuceInitialiser_GUI events;
        requirePrivateUserDirectories();
        REQUIRE(Curve::table == nullptr);
        journal.mark("boot/begin");
        auto window = std::make_unique<MainAppWindow>(String());
        journal.mark("boot/returned");
        auto& repo = *window->getSingletonRepo();
        requireProductionComposition(repo);
        journal.snapshot("work-before-observers", ColdBootstrapProof::work());
        journal.snapshot("cold-state", ColdBootstrapProof::capture(repo));
        journal.snapshot("uncommanded-defaults", PresetPreparationProof::captureState(repo, false));
        REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
        journal.mark("cold/captured-before-dispatch");
        window.reset();
        journal.mark("cold/consumers-destroyed");
        REQUIRE(Curve::table == nullptr);
    }
    journal.setScope("proof");
    journal.finish(44100.0, false);
}

TEST_CASE("Preset preparation proof logging captures diagnostics and restores an existing logger",
          "[cycle][preset-preparation-logger]") {
    const auto directory = File(String(CYCLE_SOURCE_DIR)).getParentDirectory().getChildFile("build")
            .getNonexistentChildFile("preset-preparation-logger-proof", String(), false);
    const String ordinary("proof logger ordinary diagnostic");
    const String assertion("proof-only synthetic Assertion failure diagnostic");
    ExistingLogger existing;
    {
        Journal journal(directory);
        journal.setScope("logger");
        juce::Logger::writeToLog(ordinary);
        juce::Logger::writeToLog(assertion);
        REQUIRE(juce::Logger::getCurrentLogger() == &journal);
        REQUIRE(existing.messages == 0);
        journal.finish(44100.0, false);
    }
    REQUIRE(juce::Logger::getCurrentLogger() == &existing);
    juce::Logger::writeToLog("existing logger restored after capture");
    REQUIRE(existing.messages == 1);
    const auto log = directory.getChildFile("runtime.log").loadFileAsString();
    REQUIRE(log.contains(ordinary));
    REQUIRE(log.contains(assertion));
    const auto completion = juce::JSON::parse(directory.getChildFile("logger-complete.json"));
    REQUIRE(PresetJson::intProperty(completion, "runtimeAssertionLines") == 1);
}
