#include "DefaultPatch.h"
#include "PatchState.h"
#include "Graph/DocumentReport.h"
#include "StateProvider.h"
#include "UI/CanvasChromePalette.h"
#include "UI/NodeWorkspace.h"
#include "UI/PresetBrowserPage.h"

#if CYCLE_V2_HISTORY_TEST
#include "../tests/Support/DocumentGesture.h"
#endif

namespace CycleV2 {

class Plugin final :
        public AudioProcessor
    ,   public WorkspaceAudioEngine
    ,   private Timer {
public:
    Plugin() :
            AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true))
        ,   parameters(*this) {
        load(String::fromUTF8(defaultPatch), "Ooh Aah", {}, {});
        startTimerHz(30);
    }

    ~Plugin() override {
        stopTimer();
        renderer.setPreparedGraph(nullptr);
    }

    const String getName() const override { return "Cycle 2"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override {
        const ScopedLock guard(preparation);
        return title;
    }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        return layout.getMainOutputChannelSet() == AudioChannelSet::stereo();
    }
    void changeProgramName(int, const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;

    void prepareToPlay(double rate, int size) override {
        const ScopedLock guard(preparation);
        spec.sampleRate = rate;
        spec.maximumFrameCount = (size_t) jmax(1, size);
        spec.channelLayout = ChannelLayout::LinkedStereo;
        spec.bpm = tempo.load();
        setPlaybackFormat(rate, jmax(1, size));
        preparePatch(Publication::Restore, parameters.snapshot());
        ready.store(true);
    }

    void releaseResources() override {
        const ScopedLock guard(preparation);
        renderer.setPreparedGraph(nullptr);
        graph.reset();
        ready.store(false);
        spec.maximumFrameCount = 0;
    }

    void processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) override {
        const ScopedNoDenormals denormals;
        if (!graph || buffer.getNumSamples() == 0) {
            buffer.clear();
            return;
        }
        if (auto* playHead = getPlayHead()) {
            if (auto position = playHead->getPosition()) {
                if (auto bpm = position->getBpm()) {
                    tempo.store(*bpm);
                }
            }
        }
        parameters.apply(*controls, renderer);
        const auto rate = graph->spec.sampleRate;
        auto event = midi.begin();
        for (int start = 0; start < buffer.getNumSamples();) {
            const int count = jmin((int) graph->spec.maximumFrameCount, buffer.getNumSamples() - start);
            while (event != midi.end() && (*event).samplePosition < start + count) {
                const auto item = *event++;
                if (item.numBytes <= 3) {
                    const double offset = (item.samplePosition - start) / rate;
                    midiEvents.enqueue(item.getMessage(), MidiEventSource::Hardware, time + offset,
                            parameters.utilityBus.load(std::memory_order_relaxed));
                }
            }
            float* channels[] { buffer.getWritePointer(0, start), buffer.getWritePointer(1, start) };
            renderBlock(channels, 2, count, time);
            time += count / rate;
            nextBlockTime.store(time);
            start += count;
        }
        midi.clear();
    }

  #if CYCLE_V2_HISTORY_TEST
    VST3ClientExtensions* getVST3ClientExtensions() override { return &gestureExtensions; }
  #else
    VST3ClientExtensions* getVST3ClientExtensions() override { return &stateProvider; }
  #endif

    void getStateInformation(MemoryBlock& data) override {
        const ScopedLock guard(preparation);
        lastCapture = { State::capture(json, title, assignments, parameters), position };
        MemoryOutputStream stream(data, false);
        JSON::writeToStream(stream, lastCapture.state, true);
    }

    void setStateInformation(const void* data, int size) override {
        if (!data || size <= 0) {
            return;
        }
        const auto state = JSON::parse(String::fromUTF8(static_cast<const char*>(data), size));
        if ((int) state["version"] == 1) {
            load(state["patch"].toString(), state["title"].toString(), State::readAssignments(state), state["values"]);
        }
    }

private:
    friend class PatchEditor;

    enum class Publication { Restore, Load, Edit };

    double eventTime(double timestampSeconds) const override {
        return nextBlockTime.load() + jmax(0., timestampSeconds - currentTimeSeconds());
    }

    struct PresetControls {
        String title;
        Assignments ids;
        var values;
    };

    bool selectPreset(const File& file) {
        auto loaded = GraphSerializer().loadJsonString(file.loadFileAsString());
        if (!loaded.succeeded() || loaded.graph.getNodes().empty()) {
            return false;
        }
        auto compiled = GraphCompiler().compile(loaded.graph);
        if (!compiled.succeeded()) {
            return false;
        }
        const ScopedLock guard(preparation);
        presetPlan = std::move(compiled);
        PresetControls target { file.getFileNameWithoutExtension(), {}, {} };
        return document->replacePreset(std::move(loaded),
                [this, origin = document.get(), target = std::move(target)]() mutable {
                    const ScopedLock lock(preparation);
                    if (origin == document.get()) {
                        pendingPreset = std::exchange(target, PresetControls { title, assignments, parameters.snapshot() });
                    }
                });
    }

    bool load(String source, String name, Assignments ids, var values) {
      #if CYCLE_V2_HISTORY_TEST
        auto replacement = std::make_shared<GraphDocument>(NodeGraph(), 16384);
      #else
        auto replacement = std::make_shared<GraphDocument>();
      #endif
        if (!replacement->loadJson(source, false)) {
            return false;
        }
        auto compiled = GraphCompiler().compile(replacement->graph());
        if (!compiled.succeeded()) {
            return false;
        }
        replacement->setListener([this, origin = replacement.get()](uint64_t, const GraphChangeSet& change) {
            documentChanged(*origin, change);
        });

        const ScopedLock guard(preparation);
        pendingPreset.reset();
        document = std::move(replacement);
        plan = std::move(compiled.plan);
        title = std::move(name);
        json = std::move(source);
        position = State::documentPosition(document->history());
        assignments = std::move(ids);
        parameters.resolveAssignments(assignments, document->graph(), &values);
        preparePatch(Publication::Restore, values);
        if (parameters.refreshUtilityNames(assignments, document->graph())) {
            updateHostDisplay(ChangeDetails().withParameterInfoChanged(true));
        }
        return true;
    }

    void documentChanged(const GraphDocument& origin, const GraphChangeSet& change) {
        const ScopedLock guard(preparation);
        if (&origin != document.get()) {
            return;
        }
        json = origin.toJson();
        position = State::documentPosition(origin.history());
        if (GraphPresentationModel::affectsAudio(change)) {
            auto compiled = presetPlan ? std::move(*presetPlan) : GraphCompiler().compile(origin.graph());
            presetPlan.reset();
            if (compiled.succeeded()) {
                plan = std::move(compiled.plan);
                if (pendingPreset) {
                    title = std::move(pendingPreset->title);
                    assignments = std::move(pendingPreset->ids);
                    parameters.resolveAssignments(assignments, origin.graph(), &pendingPreset->values);
                    preparePatch(Publication::Load, pendingPreset->values);
                    pendingPreset.reset();
                } else {
                    parameters.resolveAssignments(assignments, origin.graph());
                    preparePatch(Publication::Edit);
                }
            }
        }
        const bool renamed = parameters.refreshUtilityNames(assignments, origin.graph());
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true).withParameterInfoChanged(renamed));
    }

    void preparePatch(Publication publication, const var& values = {}) {
        auto playback = plan;
        auto targets = std::make_unique<PatchControls>(playback, assignments);
        auto prepared = spec.maximumFrameCount > 0
                ? RealtimeGraphRenderer::prepareGraph(std::move(playback), revision + 1, spec)
                : nullptr;
        {
            const ScopedLock swap(getCallbackLock());
            if (publication != Publication::Edit) {
                renderer.setPreparedGraph(nullptr);
                midiEvents.cancelSource(MidiEventSource::Hardware);
                parameters.restore(*targets, values, publication == Publication::Load);
            } else {
                parameters.applyEdits(*targets);
            }
            parameters.publishVoiceScope(*targets);
            controls.swap(targets);
            graph.swap(prepared);
            renderer.setPreparedGraph(graph.get());
            ++revision;
        }
    }

    std::optional<PresetControls> pendingPreset;
    std::optional<GraphCompileResult> presetPlan;
    String title;
    Assignments assignments;
    std::shared_ptr<GraphDocument> document;
    GraphExecutionPlan plan;
    std::atomic<double> nextBlockTime {};
    uint64_t revision {};

    void timerCallback() override {
        const ScopedLock guard(preparation);
        if (graph) {
            const auto bpm = tempo.load();
            if (bpm != spec.bpm && bpm > 0.) {
                spec.bpm = bpm;
                graph->executor.prepareTempo(bpm);
            }
            graph->executor.serviceNonRealtimePreparation();
        }
    }

    CriticalSection preparation;
    String json;
    AudioExecutionSpec spec;
    std::atomic<double> tempo { 120. };
    double time {};
    PluginParameters parameters;
    var position;
    StateProvider::Snapshot lastCapture;
    StateProvider stateProvider { parameters, [this](bool saved) {
        const ScopedLock guard(preparation);
        return saved ? lastCapture : StateProvider::Snapshot { State::capture(json, title, assignments, parameters), position };
    }, [this] {
        const ScopedLock guard(preparation);
        return document;
    } };
  #if CYCLE_V2_HISTORY_TEST
    Test::GestureExtensions gestureExtensions { stateProvider, document,
            [this](const File& file) { return selectPreset(file); } };
  #endif
    std::unique_ptr<PatchControls> controls;
    std::unique_ptr<RealtimeGraphRenderer::PreparedGraph> graph;
};

class PatchEditor final : public AudioProcessorEditor, private Timer {
public:
    explicit PatchEditor(Plugin& owner) :
            AudioProcessorEditor(owner)
        ,   plugin(owner) {
        setResizable(true, true);
        setResizeLimits(900, 600, 4096, 2400);
        setSize(1240, 800);
        timerCallback();
        startTimerHz(10);
    }

    void paint(Graphics& g) override {
        g.fillAll(CanvasChromePalette::canvasBackground);
    }

    void resized() override {
        if (workspace) {
            workspace->setBounds(getLocalBounds());
        }
        if (browser) {
            browser->setBounds(getLocalBounds());
        }
    }

private:
    void timerCallback() override {
        std::shared_ptr<GraphDocument> current;
        {
            const ScopedLock guard(plugin.preparation);
            if (!refreshWorkspace && document == plugin.document) {
                return;
            }
            current = plugin.document;
        }
        refreshWorkspace = false;
        attachWorkspace(std::move(current));
    }

    void attachWorkspace(std::shared_ptr<GraphDocument> current) {
        const bool usePattern = workspace != nullptr && workspace->patternAuditionSelected();
        browser.reset();
        workspace.reset();
        document = std::move(current);
        workspace = std::make_unique<NodeWorkspace>(plugin, *document);
        auto factory = File::getSpecialLocation(File::currentExecutableFile)
                .getParentDirectory().getParentDirectory().getChildFile("Resources");
        if (!factory.getChildFile("presets").isDirectory()) {
            factory = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
        }
        const auto user = File::getSpecialLocation(File::userApplicationDataDirectory)
                .getChildFile("Amaranth Audio/Cycle V2");
        factoryPresets = factory.getChildFile("presets");
        userPresets = user.getChildFile("Presets");
        workspace->configureBrowser([this](bool samples) { showBrowser(samples); });
        workspace->configurePresets({ factoryPresets, userPresets },
                [this](const File& file) { loadGraph(file); }, plugin.getProgramName(0));
        workspace->configurePatternLibrary(factory.getChildFile("patterns"), user.getChildFile("Patterns"));
        workspace->selectAuditionMode(usePattern);
        addAndMakeVisible(*workspace);
        resized();
    }

    void showBrowser(bool samples = false) {
        browser = std::make_unique<PresetBrowserPage>(
                std::vector<File> { factoryPresets, userPresets },
                [this](const File& file) { return loadGraph(file); },
                [this] {
                    closeBrowser();
                    chooseGraph();
                },
                [this] { closeBrowser(); },
                [this] { workspace->togglePreviewPlayback(); },
                nullptr, nullptr, &packSettings);
        workspace->attachBrowser(*browser, samples);
        browser->showCloseButton();
        browser->onSaveCurrent = [this] {
            closeBrowser();
            chooseGraph(userPresets.getChildFile("New Preset.cyclegraph"));
        };
        browser->setBounds(getLocalBounds());
        workspace->setVisible(false);
        addAndMakeVisible(*browser);
    }

    void closeBrowser() {
        browser->setVisible(false);
        workspace->setVisible(true);
        if (isShowing()) {
            workspace->getCanvas().grabKeyboardFocus();
        }
        MessageManager::callAsync([safe = SafePointer<PatchEditor>(this)] {
            if (safe && safe->browser && !safe->browser->isVisible()) {
                safe->browser.reset();
            }
        });
    }

    bool loadGraph(const File& file) {
        if (!plugin.selectPreset(file)) {
            return false;
        }
        // Rebuild the workspace after the browser's selection callback returns.
        refreshWorkspace = true;
        return true;
    }

    void chooseGraph(const File& destination = {}) {
        const bool save = destination != File();
        if (save && destination.getParentDirectory().createDirectory().failed()) {
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,
                    "Preset not saved", "Unable to create preset folder.");
            return;
        }
        chooser = std::make_unique<FileChooser>(save ? "Save Cycle 2 preset" : "Load Cycle 2 graph",
                destination, "*.cyclegraph");
        const int mode = save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                : FileBrowserComponent::openMode;
        chooser->launchAsync(mode | FileBrowserComponent::canSelectFiles,
                [safe = Component::SafePointer<PatchEditor>(this), save](const FileChooser& dialog) {
                    auto file = dialog.getResult();
                    if (!safe || file == File()) {
                        return;
                    }
                    if (!save) {
                        if (!safe->loadGraph(file)) {
                            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,
                                    "Preset not loaded", file.getFileName());
                        }
                        return;
                    }
                    if (file.getFileExtension().isEmpty()) {
                        file = file.withFileExtension("cyclegraph");
                    }
                    if (!safe->workspace->saveGraphToFile(file)) {
                        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,
                                "Preset not saved", file.getFileName());
                    }
                });
    }

    bool refreshWorkspace = false;
    Plugin& plugin;
    File factoryPresets;
    File userPresets;
    PropertySet packSettings;
    std::unique_ptr<PresetBrowserPage> browser;
    std::shared_ptr<GraphDocument> document;
    std::unique_ptr<NodeWorkspace> workspace;
    std::unique_ptr<FileChooser> chooser;
    TooltipWindow tooltips { this, 550 };
};

AudioProcessorEditor* Plugin::createEditor() {
    return new PatchEditor(*this);
}

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new CycleV2::Plugin();
}
