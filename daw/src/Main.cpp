#include "Hosting/EffectProbe.h"
#include "Automation/SessionTransport.h"
#include "UI/Workspace.h"
#include "UserSettings.h"

#if JUCE_MAC || JUCE_LINUX
#include <cstdlib>
#include <unistd.h>
#endif

namespace Daw {

using namespace juce;

class MainWindow final : public DocumentWindow, private MenuBarModel {
public:
    explicit MainWindow(Session& session) :
            DocumentWindow(ProjectInfo::projectName, fold.canvasBackground, allButtons) {
        setUsingNativeTitleBar(true);
        setWantsKeyboardFocus(false);
        setResizable(true, false);
        setResizeLimits(980, 660, 5000, 3000);
        auto* workspace = new Workspace(session);
        setContentOwned(workspace, true);
        const auto screen = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        centreWithSize(jmin(1392, screen.getWidth() - 40), jmin(872, screen.getHeight() - 70));
        setVisible(true);
      #if JUCE_MAC
        trackpad.emplace(*getPeer(), workspace->pinchAxis);
        setMacMainMenu(this);
      #endif
    }

    ~MainWindow() override {
      #if JUCE_MAC
        setMacMainMenu(nullptr);
      #endif
    }

    StringArray getMenuBarNames() override { return { "File" }; }
    void menuItemSelected(int, int) override {}
    PopupMenu getMenuForIndex(int, const String&) override {
        return static_cast<Workspace*>(getContentComponent())->fileMenu();
    }

    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }

private:
  #if JUCE_MAC
    std::optional<Trackpad> trackpad;
  #endif
};

class Application final : public JUCEApplication, private Timer {
public:
    const String getApplicationName() override { return ProjectInfo::projectName; }
    const String getApplicationVersion() override { return "1.0"; }

    void initialise(const String&) override {
        const auto args = getCommandLineParameterArray();
      #if JUCE_MAC
        if (args.contains("--headless") || args[0] == "--plugin-child"
                || args[0] == "--scan-child" || args[0] == "--render-child") {
            Process::setDockIconVisible(false);
        }
        if (args[0] == "--plugin-child") {
            if (args.size() == 2 && File::isAbsolutePath(args[1])) {
                worker = PluginWorker::start(File(args[1]));
            }
            if (!worker) {
                finish("Cannot open plugin transport");
            }
            return;
        }
      #endif
        if (args[0] == "--scan-child" && args.size() == 3) {
            finish(Catalog::scanChild(args[1], File(args[2])) ? "" : "No plugin found");
            return;
        }
        initialiseHostingSettings();
        auto cache = settingsDirectory().getChildFile("plugins.xml");
        if (args.contains("--temporary-catalog") || args[0] == "--render-child") {
            temporaryCatalog = std::make_unique<TemporaryFile>(".xml");
            cache = temporaryCatalog->getFile();
        }
        catalog = std::make_unique<Catalog>(cache);
        if (args[0] == "--render-child") {
            if (args.size() != 5) {
                finish("Invalid render worker arguments");
                return;
            }
            beginRender(args);
            return;
        }
        if ((args[0] == "--probe-sampler" && args.size() == 4 && args[3] == "--temporary-catalog")
                || (args[0] == "--probe" && args.size() == 2) || (args[0] == "--probe-effect" && args.size() >= 2)) {
            probe(args[1]);
            return;
        }
        const auto preferences = args.contains("--headless") || temporaryCatalog ? File()
                : cache.getSiblingFile("audio.xml");
        session = std::make_unique<Session>(*catalog, preferences, settingsDirectory().getChildFile("History"));
        // A hosted plugin may later change the process working directory.
        session->renderDirectory = File::getCurrentWorkingDirectory();
        if (!args.contains("--headless")) {
            window = std::make_unique<MainWindow>(*session);
            // Open the output before loading plugins so they prepare once, at the device rate.
            // Play retries and reports the error if no device was available at launch.
            session->startDevice();
        }
        startAgentSession(args);
    }

    void systemRequestedQuit() override {
        if (window) {
            static_cast<Workspace*>(window->getContentComponent())->confirmDiscard([] { quit(); });
        } else {
            quit();
        }
    }

    void shutdown() override {
        stopTimer();
        worker.reset();
        bounce.reset();
        transport.reset();
        if (sessionDirectory != File()) {
            sessionDirectory.deleteFile();
        }
        window.reset();
        session.reset();
        editor.reset();
        if (instance) {
            instance->releaseResources();
        }
        instance.reset();
        catalog.reset();
    }

private:
    void beginRender(const StringArray& args) {
        renderResult = File(args[4]);
        Tree project;
        auto read = readProject(File(args[2]), project);
        renderRequest = File(args[3]);
        auto options = JSON::parse(renderRequest);
        if (read.failed() || !options.isObject() || !File(args[1]).setAsCurrentWorkingDirectory()) {
            auto error = read.failed() ? read.getErrorMessage() : String("Invalid render request or directory");
            renderResult.replaceWithText(JSON::toString(object({ { "status", "failed" }, { "error", error } })));
            finish(error);
            return;
        }
        bounce = std::make_unique<Render>(project, options);
        bounce->begin(*catalog, {}, 2000);
        startTimer(40);
    }

    void timerCallback() override {
        if (!renderRequest.existsAsFile()) {
            bounce->cancel();
        }
        if (bounce->finished()) {
            stopTimer();
            finish(renderResult.replaceWithText(JSON::toString(bounce->status())) ? "" : "Cannot write render result");
        }
    }

    String createSessionPath() {
      #if JUCE_MAC || JUCE_LINUX
        auto pattern = ("/tmp/strata-" + String(::getuid()) + "-" + String(::getpid()) + "-XXXXXX").toStdString();
        if (auto* directory = ::mkdtemp(pattern.data())) {
            sessionDirectory = File(String::fromUTF8(directory));
            return sessionDirectory.getChildFile("agent.sock").getFullPathName();
        }
      #endif
        return {};
    }

    void startAgentSession(const StringArray& args) {
        const int index = args.indexOf("--agent-session");
        const auto path = index >= 0 ? args[index + 1] : createSessionPath();
        String message = "Expected a fresh absolute socket path";
        if (File::isAbsolutePath(path) && !File(path).exists()) {
            transport = std::make_unique<Amaranth::SessionTransport>(
                    [this](const var& command) { return dispatch(command); });
            if (transport->start(path, message)) {
                return;
            }
        }
        if (index >= 0 || !window) {
            finish("Cannot open session socket: " + message);
        } else {
            Logger::writeToLog("Strata agent session unavailable: " + message);
        }
    }

    var dispatch(const var& command) {
        const int previous = session->revision();
        auto result = session->dispatch(command);
        if (window && previous != session->revision()) {
            static_cast<Workspace*>(window->getContentComponent())->logEdit(
                    "r" + String(session->revision()) + "   " + action(command));
        }
        return result;
    }

    void finish(const String& error) {
        if (error.isNotEmpty()) {
            std::cerr << error << std::endl;
            setApplicationReturnValue(1);
        }
        quit();
    }

    void probe(String path) {
        catalog->scan(path, [this, path](Catalog::ScanResult result) {
            const auto& error = result.error;
            auto type = catalog->plugins.getTypeForFile(path);
            if (!type || error.isNotEmpty()) {
                finish(error.isEmpty() ? "Missing plugin" : error);
                return;
            }
            catalog->formats.createPluginInstanceAsync(*type, 48000, 512,
                    [this](std::unique_ptr<AudioPluginInstance> plugin, const String& failure) {
                        if (!plugin) {
                            finish(failure);
                            return;
                        }
                        instance = std::move(plugin);
                        auto args = getCommandLineParameterArray();
                        if (args[0] == "--probe-effect") {
                            args.removeRange(0, 2);
                            args.removeString("--temporary-catalog");
                            auto error = probeEffect(*instance, args);
                            if (error.isNotEmpty()) {
                                finish(error);
                                return;
                            }
                            editor = std::make_unique<EditorWindow>(*instance);
                            Timer::callAfterDelay(1200, [this] { finish({}); });
                        } else if (args[0] == "--probe-sampler") {
                            probeSampler(args[2]);
                        } else {
                            testInstrument(false);
                        }
                    });
        });
    }

    void probeSampler(const String& path) {
        instance->prepareToPlay(48000, 512);
        editor = std::make_unique<EditorWindow>(*instance);
        editor->setTheme(true);
        const auto sample = object({ { "sample", path }, { "offset", 100 }, { "end", 4510 } });
        const DragAndDropTarget::SourceDetails drop(sample, nullptr, {});
        if (!editor->isInterestedInDragSource(drop)) {
            finish("Sample editor unavailable");
            return;
        }
        editor->itemDropped(drop);
        Timer::callAfterDelay(1500, [this] { testInstrument(true); });
    }

    void testInstrument(bool preview) {
        if (!preview) {
            instance->prepareToPlay(48000, 512);
        }
        MemoryBlock state;
        instance->getStateInformation(state);
        if (!preview) {
            instance->setStateInformation(state.getData(), (int) state.getSize());
        }
        AudioBuffer<float> block(jmax(2, instance->getTotalNumOutputChannels()), 512);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1, 60, (uint8) 110), 0);
        float peak = 0;
        float tail = 0;
        for (int i = 0; i < 48; ++i) {
            block.clear();
            if (i == 32) {
                midi.addEvent(MidiMessage::noteOff(1, 60), 0);
            }
            instance->processBlock(block, midi);
            midi.clear();
            peak = jmax(peak, block.getMagnitude(0, 512));
            if (i >= 16) {
                tail = jmax(tail, block.getMagnitude(0, 512));
            }
        }
        std::cout << instance->getName() << " peak=" << peak << " state=" << state.getSize()
                << " parameters=" << instance->getParameters().size()
                << " programs=" << instance->getNumPrograms() << std::endl;
        if (!preview) {
            editor = std::make_unique<EditorWindow>(*instance);
        }
        if (preview && tail > .0001f) {
            finish("Sampler played past the selected region");
            return;
        }
        Timer::callAfterDelay(500, [this, peak] {
            finish(peak > 0 && std::isfinite(peak) ? "" : "No valid signal");
        });
    }

    std::unique_ptr<PluginWorker> worker;
    std::unique_ptr<TemporaryFile> temporaryCatalog;
    std::unique_ptr<Catalog> catalog;
    File renderRequest;
    File renderResult;
    std::unique_ptr<Render> bounce;
    std::unique_ptr<Session> session;
    std::unique_ptr<MainWindow> window;
    File sessionDirectory;
    std::unique_ptr<Amaranth::SessionTransport> transport;
    std::unique_ptr<AudioPluginInstance> instance;
    std::unique_ptr<EditorWindow> editor;
};

}

START_JUCE_APPLICATION(Daw::Application)
