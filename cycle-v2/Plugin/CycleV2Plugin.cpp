#include "AutomationPanel.h"
#include "DefaultPatch.h"
#include "UI/CanvasChromePalette.h"
#include "UI/LibraryIconRenderer.h"
#include "UI/NodeWorkspace.h"
#include "UI/PresetBrowserLookAndFeel.h"

namespace CycleV2 {

class Plugin final :
        public AudioProcessor
    ,   public WorkspaceAudioEngine
    ,   private Timer {
public:
    Plugin() :
            AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true))
        ,   parameters(*this) {
        load(String::fromUTF8(defaultPatch), "Ooh Aah", {}, {}, false);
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
                    enqueueHardwareMidi(item.getMessage(), time, offset);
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

    void getStateInformation(MemoryBlock& data) override {
        const ScopedLock guard(preparation);
        auto state = std::make_unique<DynamicObject>();
        state->setProperty("version", 1);
        state->setProperty("patch", json);
        state->setProperty("title", title);
        state->setProperty("unison", assignments.unison);
        state->setProperty("delay", assignments.delay);
        state->setProperty("reverb", assignments.reverb);
        Array<var> utilities;
        for (const auto& id : assignments.utilities) {
            utilities.add(id);
        }
        state->setProperty("utilities", utilities);
        state->setProperty("values", parameters.snapshot());
        MemoryOutputStream stream(data, false);
        JSON::writeToStream(stream, var(state.release()), true);
    }

    void setStateInformation(const void* data, int size) override {
        if (!data || size <= 0) {
            return;
        }
        const auto state = JSON::parse(String::fromUTF8(static_cast<const char*>(data), size));
        if ((int) state["version"] == 1) {
            Assignments ids { state["unison"].toString(), state["delay"].toString(), state["reverb"].toString() };
            const auto utilities = state["utilities"];
            for (int i = 0; i < jmin((int) utilityCount, utilities.size()); ++i) {
                ids.assignUtility((size_t) i, utilities[i].toString());
            }
            load(state["patch"].toString(), state["title"].toString(), std::move(ids), state["values"], false);
        }
    }

private:
    friend class PatchEditor;

    enum class Publication { Restore, Load, Edit };

    double eventTime(double timestampSeconds) const override {
        return nextBlockTime.load() + jmax(0., timestampSeconds - currentTimeSeconds());
    }

    bool load(String source, String name, Assignments ids, const var& values, bool notify) {
        auto replacement = std::make_shared<GraphDocument>();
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
        document = std::move(replacement);
        plan = std::move(compiled.plan);
        title = std::move(name);
        json = std::move(source);
        assignments = std::move(ids);
        refreshNodes();
        preparePatch(notify ? Publication::Load : Publication::Restore, values);
        return true;
    }

    void documentChanged(const GraphDocument& origin, const GraphChangeSet& change) {
        const ScopedLock guard(preparation);
        if (&origin != document.get()) {
            return;
        }
        json = origin.toJson();
        if (GraphPresentationModel::affectsAudio(change)) {
            auto compiled = GraphCompiler().compile(origin.graph());
            if (compiled.succeeded()) {
                plan = std::move(compiled.plan);
                refreshNodes();
                preparePatch(Publication::Edit);
            }
        }
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }

    void refreshNodes() {
        nodes.clear();
        for (const auto& node : document->graph().getNodes()) {
            if (node.kind != NodeKind::ModulationSource
                    || ModulationSource::buildConfiguration(node.parameters)->mode == ModulationSourceMode::Constant) {
                nodes.emplace_back(node.kind, node.id);
            }
        }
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
            controls.swap(targets);
            graph.swap(prepared);
            renderer.setPreparedGraph(graph.get());
            ++revision;
        }
    }

    void assign(String Assignments::* field, const String& id, int utility = -1) {
        const ScopedLock guard(preparation);
        auto ids = assignments;
        if (field) {
            ids.*field = id;
        } else if (!ids.assignUtility((size_t) utility, id)) {
            return;
        }
        auto values = parameters.snapshot();
        const String prefix = field == &Assignments::unison ? "unison."
                : field == &Assignments::delay ? "delay."
                : field == &Assignments::reverb ? "reverb." : "";
        for (const auto* param : getParameters()) {
            const auto& target = static_cast<const Amaranth::HostParameter&>(*param);
            const auto key = target.getParameterID();
            if (field ? key.startsWith(prefix) : parameters.utilityIndex(target) == utility) {
                values.getDynamicObject()->removeProperty(key);
            }
        }
        assignments = std::move(ids);
        preparePatch(Publication::Load, values);
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }

    String title;
    Assignments assignments;
    std::vector<std::pair<NodeKind, String>> nodes;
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
    std::unique_ptr<PatchControls> controls;
    std::unique_ptr<RealtimeGraphRenderer::PreparedGraph> graph;
};

class PatchEditor final : public AudioProcessorEditor, private Timer {
public:
    explicit PatchEditor(Plugin& owner) :
            AudioProcessorEditor(owner)
        ,   plugin(owner)
        ,   automation(owner, owner.parameters, [&owner](auto field, const auto& id, int utility) {
                owner.assign(field, id, utility);
            }) {
        addAndMakeVisible(title);
        title.setFont(FontOptions(16.f).withStyle("Bold"));
        title.setColour(Label::textColourId, CanvasChromePalette::text);
        addAndMakeVisible(open);
        open.onClick = [this] { chooseGraph(); };
        addChildComponent(automation);
        addAndMakeVisible(toggle);
        for (auto* button : { &open, &toggle }) {
            button->setLookAndFeel(&headerStyle);
            button->setColour(TextButton::buttonColourId, CanvasChromePalette::raisedSurface);
            button->setColour(TextButton::buttonOnColourId, CanvasChromePalette::border);
            button->setColour(TextButton::textColourOffId, CanvasChromePalette::text);
            button->setColour(TextButton::textColourOnId, CanvasChromePalette::focus);
            button->setWantsKeyboardFocus(true);
            button->setMouseCursor(MouseCursor::PointingHandCursor);
        }
        LibraryIconRenderer::configure(open, LibraryIcon::Import, "Load graph");
        toggle.getProperties().set("quietAction", true);
        toggle.getProperties().set("disclosure", true);
        toggle.setComponentID("plugin.automation");
        toggle.setClickingTogglesState(true);
        toggle.onClick = [this] { resized(); };
        setResizable(true, true);
        setResizeLimits(900, 600, 4096, 2400);
        setSize(1240, 800);
        timerCallback();
        startTimerHz(10);
    }

    void paint(Graphics& g) override {
        g.fillAll(CanvasChromePalette::canvasBackground);
        g.setColour(CanvasChromePalette::surface);
        g.fillRect(0, 0, getWidth(), headerHeight);
        g.setColour(CanvasChromePalette::border);
        g.drawHorizontalLine(headerHeight - 1, 0.f, (float) getWidth());
    }

    void resized() override {
        auto area = getLocalBounds();
        auto top = area.removeFromTop(headerHeight).reduced(8, 4);
        open.setBounds(top.removeFromLeft(32));
        toggle.setBounds(top.removeFromRight(96));
        title.setBounds(top);

        const bool show = toggle.getToggleState();
        const bool docked = area.getWidth() >= 760 + panelWidth;
        automation.setVisible(show);
        if (show) {
            automation.setBounds(docked ? area.removeFromRight(panelWidth)
                    : area.withSizeKeepingCentre(jmin(680, area.getWidth()), area.getHeight()));
        }
        if (workspace) {
            workspace->setVisible(!show || docked);
            workspace->setBounds(area);
        }
    }

private:
    static constexpr int headerHeight = 38;
    static constexpr int panelWidth = 424;

    void timerCallback() override {
        std::shared_ptr<GraphDocument> current;
        {
            const ScopedLock guard(plugin.preparation);
            if (revision == plugin.revision) {
                return;
            }
            revision = plugin.revision;
            current = plugin.document;
            title.setText(plugin.title, dontSendNotification);
            automation.refresh(plugin.parameters, *plugin.controls, plugin.assignments, plugin.nodes);
        }
        if (current != document) {
            attachWorkspace(std::move(current));
        }
    }

    void attachWorkspace(std::shared_ptr<GraphDocument> current) {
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
        const auto presets = user.getChildFile("Presets");
        workspace->configurePresetSidebar(
                { factory.getChildFile("presets"), presets },
                [this](const File& file) { return loadGraph(file); },
                [this] { chooseGraph(); },
                [this, presets] { chooseGraph(presets.getChildFile("New Preset.cyclegraph")); });
        workspace->configurePatternLibrary(factory.getChildFile("patterns"), user.getChildFile("Patterns"));
        addChildComponent(*workspace);
        resized();
    }

    bool loadGraph(const File& file) {
        if (!plugin.load(file.loadFileAsString(), file.getFileNameWithoutExtension(), {}, {}, true)) {
            title.setText("Unable to load " + file.getFileName(), dontSendNotification);
            return false;
        }
        plugin.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
        return true;
    }

    void chooseGraph(const File& destination = {}) {
        const bool save = destination != File();
        if (save && destination.getParentDirectory().createDirectory().failed()) {
            title.setText("Unable to create preset folder", dontSendNotification);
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
                        safe->loadGraph(file);
                        return;
                    }
                    if (file.getFileExtension().isEmpty()) {
                        file = file.withFileExtension("cyclegraph");
                    }
                    if (safe->workspace->saveGraphToFile(file)) {
                        safe->workspace->refreshPresetSidebarIndex();
                    } else {
                        safe->title.setText("Unable to save " + file.getFileName(), dontSendNotification);
                    }
                });
    }

    Plugin& plugin;
    uint64_t revision {};
    PresetBrowserLookAndFeel headerStyle;
    TextButton open;
    TextButton toggle { "Automation" };
    Label title;
    AutomationPanel automation;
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
