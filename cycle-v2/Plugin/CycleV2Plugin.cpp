#include "DefaultPatch.h"
#include "UI/CanvasChromePalette.h"
#include "PatchControls.h"
#include "Graph/GraphSerializer.h"

namespace CycleV2 {

class Plugin final : public AudioProcessor, private Timer {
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
        load(json, title, assignments, parameters.snapshot(), false);
    }

    void releaseResources() override {
        const ScopedLock guard(preparation);
        renderer.setPreparedGraph(nullptr);
        graph.reset();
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
                    events.enqueue(item.getMessage(), MidiEventSource::Hardware,
                            time + (item.samplePosition - start) / rate);
                }
            }
            float* channels[] { buffer.getWritePointer(0, start), buffer.getWritePointer(1, start) };
            renderer.process(events, channels, 2, count, rate, time);
            time += count / rate;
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

    bool load(String source, String name, Assignments ids, var values, bool notify) {
        const ScopedLock guard(preparation);
        auto loaded = GraphSerializer().loadJsonString(source);
        if (!loaded.succeeded()) {
            return false;
        }
        auto compiled = GraphCompiler().compile(loaded.graph);
        if (!compiled.succeeded()) {
            return false;
        }
        auto targets = std::make_unique<PatchControls>(compiled.plan, ids);
        auto prepared = spec.maximumFrameCount > 0
                ? RealtimeGraphRenderer::prepareGraph(std::move(compiled.plan), revision + 1, spec)
                : nullptr;
        nodes.clear();
        for (const auto& node : loaded.graph.getNodes()) {
            if (node.kind != NodeKind::ModulationSource
                    || ModulationSource::buildConfiguration(node.parameters)->mode == ModulationSourceMode::Constant) {
                nodes.emplace_back(node.kind, node.id);
            }
        }
        title = std::move(name);
        json = std::move(source);
        assignments = std::move(ids);
        {
            const ScopedLock swap(getCallbackLock());
            renderer.setPreparedGraph(nullptr);
            events.cancelSource(MidiEventSource::Hardware);
            controls.swap(targets);
            graph.swap(prepared);
            parameters.restore(*controls, values, notify);
            renderer.setPreparedGraph(graph.get());
            time = 0.;
            ++revision;
        }
        return true;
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
        load(json, title, std::move(ids), values, true);
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }

    String title;
    Assignments assignments;
    std::vector<std::pair<NodeKind, String>> nodes;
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
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue events;
};

class PatchEditor final : public AudioProcessorEditor, private Timer {
public:
    explicit PatchEditor(Plugin& owner) : AudioProcessorEditor(owner), plugin(owner) {
        addAndMakeVisible(title);
        title.setFont(FontOptions(18.f).withStyle("Bold"));
        addAndMakeVisible(open);
        open.onClick = [this] { chooseGraph(); };

        addAndMakeVisible(viewport);
        viewport.setViewedComponent(&content, false);
        viewport.setScrollBarsShown(true, false);
        for (auto* param : owner.getParameters()) {
            auto& target = dynamic_cast<Amaranth::HostParameter&>(*param);
            auto& row = *rows.emplace_back(std::make_unique<Row>());
            row.target = &target;
            row.name.setText(param->getName(64), dontSendNotification);
            row.name.setColour(Label::textColourId, CanvasChromePalette::text);
            auto& slider = row.slider;
            slider.setRange(0., 1.);
            slider.setTextBoxStyle(Slider::TextBoxRight, false, 100, 24);
            slider.setDoubleClickReturnValue(true, param->getDefaultValue());
            slider.setColour(Slider::trackColourId, CanvasChromePalette::focus);
            slider.setColour(Slider::thumbColourId, CanvasChromePalette::text);
            slider.setColour(Slider::textBoxOutlineColourId, CanvasChromePalette::border);
            slider.textFromValueFunction = [param](double v) {
                return param->getText((float) v, 16) + " " + param->getLabel();
            };
            slider.valueFromTextFunction = [param](const String& text) {
                return (double) param->getValueForText(text);
            };
            slider.updateText();
            bindings.bind(target, slider);
            content.addAndMakeVisible(row.name);
            content.addAndMakeVisible(slider);
            row.utility = plugin.parameters.utilityIndex(target);
            if (row.utility >= 0) {
                content.addAndMakeVisible(row.source);
                row.source.onChange = [this, &row] {
                    const auto id = row.source.getSelectedId() > 1 ? row.source.getText() : String();
                    plugin.assign(nullptr, id, row.utility);
                };
            }
        }
        bindings.refresh();
        std::stable_partition(rows.begin(), rows.end(), [](const auto& row) { return row->utility < 0; });

        for (auto& slot : slots) {
            addAndMakeVisible(slot.name);
            addAndMakeVisible(slot.menu);
            slot.name.setText(slot.label, dontSendNotification);
            slot.name.setColour(Label::textColourId, CanvasChromePalette::mutedText);
            slot.menu.onChange = [this, &slot] {
                plugin.assign(slot.field, slot.menu.getSelectedId() > 1 ? slot.menu.getText() : String());
            };
        }
        timerCallback();
        startTimerHz(10);
        setSize(630, 608);
    }

    void paint(Graphics& g) override {
        g.fillAll(CanvasChromePalette::canvasBackground);
        g.setColour(CanvasChromePalette::surface);
        g.fillRect(0, 48, getWidth(), 66);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(14, 0);
        auto top = area.removeFromTop(48).reduced(0, 10);
        open.setBounds(top.removeFromRight(116));
        title.setBounds(top);
        auto selectors = area.removeFromTop(66).reduced(0, 5);
        for (auto& slot : slots) {
            auto item = selectors.removeFromLeft(area.getWidth() / 3).reduced(4, 0);
            slot.name.setBounds(item.removeFromTop(23));
            slot.menu.setBounds(item.removeFromTop(27));
        }
        viewport.setBounds(area.reduced(0, 6));
        content.setSize(viewport.getWidth() - viewport.getScrollBarThickness(), 33 * (int) rows.size());
        auto lines = content.getLocalBounds();
        for (auto& row : rows) {
            auto line = lines.removeFromTop(33);
            row->name.setBounds(line.removeFromLeft(176));
            if (row->utility >= 0) {
                row->source.setBounds(line.removeFromLeft(138).reduced(3, 4));
            }
            row->slider.setBounds(line);
        }
    }

private:
    struct Row {
        Amaranth::HostParameter* target {};
        Label name;
        Slider slider;
        int utility { -1 };
        ComboBox source;
    };

    struct Slot {
        String label;
        NodeKind kind;
        String Assignments::* field;
        Label name;
        ComboBox menu {};
    };

    void timerCallback() override {
        const ScopedTryLock guard(plugin.preparation);
        if (!guard.isLocked() || revision == plugin.revision) {
            return;
        }
        revision = plugin.revision;
        title.setText(plugin.title, dontSendNotification);
        for (auto& row : rows) {
            const bool assigned = plugin.parameters.isAssigned(*row->target, *plugin.controls);
            row->slider.setEnabled(assigned);
            row->name.setAlpha(assigned ? 1.f : 0.5f);
            if (row->utility >= 0) {
                refreshMenu(row->source, NodeKind::ModulationSource, plugin.assignments.utilities[(size_t) row->utility]);
            }
        }
        for (auto& slot : slots) {
            refreshMenu(slot.menu, slot.kind, plugin.assignments.*slot.field);
        }
    }

    void refreshMenu(ComboBox& menu, NodeKind type, const String& assigned) {
        menu.clear(dontSendNotification);
        menu.addItem("Unassigned", 1);
        int chosen = 1;
        const auto& utilities = plugin.assignments.utilities;
        for (const auto& [kind, id] : plugin.nodes) {
            if (kind != type) {
                continue;
            }
            const int item = menu.getNumItems() + 1;
            menu.addItem(id, item);
            if (id == assigned) {
                chosen = item;
            } else if (kind == NodeKind::ModulationSource
                    && std::find(utilities.begin(), utilities.end(), id) != utilities.end()) {
                menu.setItemEnabled(item, false);
            }
        }
        menu.setSelectedId(chosen, dontSendNotification);
    }

    void chooseGraph() {
        chooser = std::make_unique<FileChooser>("Load Cycle 2 graph", File(), "*.cyclegraph");
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe = Component::SafePointer<PatchEditor>(this)](const FileChooser& dialog) {
                    const File file = dialog.getResult();
                    if (!safe || !file.existsAsFile()) {
                        return;
                    }
                    auto& owner = safe->plugin;
                    if (owner.load(file.loadFileAsString(), file.getFileNameWithoutExtension(), {}, {}, true)) {
                        owner.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
                    } else {
                        safe->title.setText("Unable to load " + file.getFileName(), dontSendNotification);
                    }
                });
    }

    Plugin& plugin;
    uint64_t revision {};
    TextButton open { "Load graph..." };
    Label title;
    Component content;
    Viewport viewport;
    Slot slots[3] {
        { "Unison", NodeKind::Unison, &Assignments::unison },
        { "Delay", NodeKind::Delay, &Assignments::delay },
        { "Reverb", NodeKind::Reverb, &Assignments::reverb }
    };
    std::vector<std::unique_ptr<Row>> rows;
    Amaranth::HostParameters bindings;
    std::unique_ptr<FileChooser> chooser;
};

AudioProcessorEditor* Plugin::createEditor() {
    return new PatchEditor(*this);
}

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new CycleV2::Plugin();
}
