#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "TestWorker.h"
#include "UI/Workspace.h"
#include "UI/ParameterEditor.h"
#include "UI/SpectrumLane.h"

namespace {
using namespace juce;
using namespace Daw;

// A unit step per active note makes every transition measurable to one sample.
class Probe final : public AudioPluginInstance {
public:
    explicit Probe(const PluginDescription& desc) :
            AudioPluginInstance(layout(desc)), description(desc) {
        if (desc.name == "Delay") {
            setLatencySamples(7);
        }
    }

    static BusesProperties layout(const PluginDescription& desc) {
        BusesProperties buses;
        if (!desc.isInstrument) {
            buses.addBus(true, "In", AudioChannelSet::stereo(), true);
        }
        buses.addBus(false, "Out", AudioChannelSet::stereo(), true);
        if (desc.name == "Multi") {
            buses.addBus(false, "Two", AudioChannelSet::stereo(), false);
            buses.addBus(false, "Three", AudioChannelSet::stereo(), false);
        }
        return buses;
    }

    std::function<void()> onProcess;

    void processBlock(AudioBuffer<float>& block, MidiBuffer& midi) override {
        if (onProcess) {
            onProcess();
        }
        if (description.name == "Multi") {
            for (auto event : midi) {
                const auto message = event.getMessage();
                if (message.isNoteOn()) {
                    ++starts;
                    const int channel = message.getChannel();
                    const int pair = channel == 16 ? 2 : channel - 1;
                    if (pair < 3) {
                        voices[pair] = (float) channel;
                    }
                }
            }
            for (int ch = 0; ch < block.getNumChannels(); ++ch) {
                FloatVectorOperations::fill(block.getWritePointer(ch), voices[ch / 2], block.getNumSamples());
            }
        } else if (description.isInstrument) {
            auto it = midi.begin();
            for (int i = 0; i < block.getNumSamples(); ++i) {
                while (it != midi.end() && (*it).samplePosition == i) {
                    auto event = (*it).getMessage();
                    if (event.isAllNotesOff() && !ignoreAllNotesOff) {
                        held = 0;
                    } else if (event.isNoteOn()) {
                        lastNote = event.getNoteNumber();
                        ++starts;
                        ++held;
                    } else if (event.isNoteOff() && held > 0) {
                        --held;
                    }
                    ++it;
                }
                for (int ch = 0; ch < 2; ++ch) {
                    block.setSample(ch, i, (float) held);
                }
            }
        } else if (description.name == "Delay") {
            for (int i = 0; i < block.getNumSamples(); ++i) {
                for (int ch = 0; ch < 2; ++ch) {
                    std::swap(block.getWritePointer(ch)[i], delay[ch][cursor]);
                }
                cursor = (cursor + 1) % 7;
            }
        } else if (description.name == "Overload") {
            block.setSample(0, 0, std::numeric_limits<float>::quiet_NaN());
            block.setSample(0, 1, std::numeric_limits<float>::infinity());
            block.setSample(1, 0, 2.f);
            block.setSample(1, 1, -2.f);
        } else if (description.name == "Trim") {
            block.applyGain(getParameters()[0]->getValue());
        } else if (description.name == "Double") {
            block.applyGain(2.f);
        } else {
            for (int ch = 0; ch < 2; ++ch) {
                FloatVectorOperations::add(block.getWritePointer(ch), 1.f, block.getNumSamples());
            }
        }
    }

    bool ignoreAllNotesOff = false;
    int lastNote = -1;
    int starts = 0;

    void fillInPluginDescription(PluginDescription& desc) const override { desc = description; }
    const String getName() const override { return description.name; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return description.isInstrument; }
    bool producesMidi() const override { return false; }
    AudioProcessorEditor* createEditor() override {
        if (!hasEditor()) {
            return nullptr;
        }
        auto* editor = new GenericAudioProcessorEditor(*this);
        editor->setSize(320, 200);
        return editor;
    }
    bool hasEditor() const override { return description.name == "Editor probe"; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock& state) override { state = preset; }
    void setStateInformation(const void* data, int size) override { preset = MemoryBlock(data, (size_t) size); }

    MemoryBlock preset;

private:
    const PluginDescription description;
    float voices[3] {};
    int held = 0;
    int cursor = 0;
    float delay[2][7] {};
};

struct GestureLog final : AudioProcessorParameter::Listener {
    void parameterValueChanged(int, float value) override { values.push_back(value); }
    void parameterGestureChanged(int, bool start) override { edges.push_back(start); }

    std::vector<float> values;
    std::vector<bool> edges;
};

template<class T>
T* findControl(Component& owner, const String& name) {
    for (auto* child : owner.getChildren()) {
        if (auto* match = dynamic_cast<T*>(child); match && child->getName() == name) {
            return match;
        }
        if (auto* nested = findControl<T>(*child, name)) {
            return nested;
        }
    }
    return nullptr;
}

TEST_CASE("Hosted views preserve normalized edits and remember explicit choices per plugin", "[daw][plugin-editor]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile store(".xml");
    PluginDescription type;
    type.name = "Editor probe";
    type.pluginFormatName = "AudioUnit";
    type.fileOrIdentifier = "AudioUnit:Effects/aufx,test,appl";
    Probe processor(type);
    auto gain = std::make_unique<AudioParameterFloat>(ParameterID("gain", 1), "Gain",
            NormalisableRange<float>(-60.f, 12.f), -24.f);
    auto* parameter = gain.get();
    processor.addHostedParameterGroup(std::make_unique<AudioProcessorParameterGroup>("main", "Main", " ",
            std::move(gain), std::make_unique<AudioParameterBool>(ParameterID("sync", 1), "Sync", false),
            std::make_unique<AudioParameterChoice>(ParameterID("mode", 1), "Mode", StringArray { "A", "B", "C" }, 0)));

    GestureLog log;
    parameter->addListener(&log);
    {
        bool edited = false;
        EditorWindow window(processor, store.getFile(), false, [&] { edited = true; });
        auto* editor = dynamic_cast<ParameterEditor*>(window.getContentComponent());
        REQUIRE(editor);
        auto* knob = findControl<Slider>(*editor, "Gain");
        auto* field = findControl<TextEditor>(*editor, "Gain");
        auto* choice = findControl<ComboBox>(*editor, "Mode");
        auto* toggle = findControl<TextButton>(*editor, "Sync");
        REQUIRE(knob);
        REQUIRE(field);
        REQUIRE(choice);
        REQUIRE(toggle);
        REQUIRE(knob->getBounds().getCentreX() == field->getBounds().getCentreX());
        const auto now = Time::getCurrentTime();
        const Point<float> origin(40, 30);
        MouseEvent down(Desktop::getInstance().getMainMouseSource(), origin, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, knob, knob, now, origin, now, 1, false);
        REQUIRE_FALSE(edited);
        knob->mouseDown(down);
        knob->mouseDrag(down.withNewPosition(origin.translated(0, -30)));
        knob->mouseDrag(down.withNewPosition(origin.translated(0, -60)));
        knob->mouseUp(down);
        REQUIRE(log.edges == std::vector<bool> { true, false });
        REQUIRE(edited);
        REQUIRE(log.values.size() == 2);
        REQUIRE(approximatelyEqual(log.values.back(), 0.7f));
        MouseEvent shift(down.source, origin, ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, knob, knob, now, origin, now, 1, false);
        knob->mouseDown(shift);
        knob->mouseDrag(shift.withNewPosition(origin.translated(0, -60)));
        knob->mouseUp(shift);
        REQUIRE(approximatelyEqual(log.values.back(), 0.72f));
        knob->mouseDoubleClick(down);
        REQUIRE(approximatelyEqual(parameter->get(), -24.f));

        field->setText("-6", false);
        field->onFocusLost();
        REQUIRE(approximatelyEqual(parameter->get(), -6.f));
        field->setText("invalid", false);
        field->onFocusLost();
        REQUIRE(approximatelyEqual(parameter->get(), -6.f));
        choice->setSelectedItemIndex(1, sendNotificationSync);
        toggle->setToggleState(true, sendNotificationSync);
        REQUIRE(processor.getParameters()[1]->getValue() == 1.f);
        REQUIRE(processor.getParameters()[2]->getValue() == 0.5f);
        edited = false;
        parameter->setValueNotifyingHost(0.25f);
        editor->resized();
        REQUIRE(knob->getValue() == 0.25);
        REQUIRE_FALSE(edited);
        window.setTheme(true);
        knob->mouseDown(down);
        findControl<TextButton>(window, "Native")->onClick();
        REQUIRE(log.edges.back() == false);
        REQUIRE(processor.getActiveEditor() == window.getContentComponent());
        findControl<TextButton>(window, "Generic")->onClick();
        REQUIRE(processor.getActiveEditor() == nullptr);
        REQUIRE(dynamic_cast<GenericAudioProcessorEditor*>(window.getContentComponent()));
        REQUIRE(parameter->get() == -42.f);
    }
    parameter->removeListener(&log);
    {
        EditorWindow reopened(processor, store.getFile());
        REQUIRE(dynamic_cast<GenericAudioProcessorEditor*>(reopened.getContentComponent()));
        findControl<TextButton>(reopened, "Strata")->onClick();
        REQUIRE(findControl<Slider>(reopened, "Gain")->getValue() == 0.25);
    }
    type.fileOrIdentifier = "AudioUnit:Effects/aufx,test,abcd";
    Probe other(type);
    EditorWindow thirdParty(other, store.getFile());
    REQUIRE(other.getActiveEditor() != nullptr);
}

TEST_CASE("Scaled AU text entry and scrolling work without a native view", "[daw][plugin-editor]") {
    ScopedJuceInitialiser_GUI gui;
    struct Seconds final : AudioParameterFloat {
        explicit Seconds(int index) :
                AudioParameterFloat(ParameterID("time" + String(index), 1), "Time " + String(index),
                        NormalisableRange<float>(0.001f, 0.031f), 0.002f) {}

        // Mirror JUCE AU's raw-number fallback on a scaled display range.
        float getValueForText(const String& text) const override { return text.getFloatValue(); }
        String getText(float value, int) const override { return String(convertFrom0to1(value), 5); }
    };

    PluginDescription type;
    type.name = "Headless";
    Probe processor(type);
    for (int i = 0; i < 200; ++i) {
        processor.addHostedParameter(std::make_unique<Seconds>(i));
    }
    EditorWindow window(processor);
    REQUIRE(dynamic_cast<GenericAudioProcessorEditor*>(window.getContentComponent()));
    findControl<TextButton>(window, "Strata")->onClick();
    window.setSize(240, 240);
    auto* view = findControl<Viewport>(*window.getContentComponent(), {});
    REQUIRE(view);
    view->setViewPosition(0, view->getViewedComponent()->getHeight());
    auto* field = findControl<TextEditor>(*view, "Time 199");
    REQUIRE(field);
    REQUIRE(view->getLocalArea(field, field->getLocalBounds()).getBottom() < view->getHeight());
    auto* parameter = processor.getParameters().getLast();
    for (const auto value : { 0.f, 0.5f, 1.f }) {
        field->setText(parameter->getText(value, 64), false);
        field->onFocusLost();
        REQUIRE(approximatelyEqual(parameter->getValue(), value, absoluteTolerance(0.00001f)));
    }
    field->setText("1.5", false);
    field->onFocusLost();
    REQUIRE(parameter->getValue() == 1.f);
}

TEST_CASE("Strata hides only the complete JUCE VST3 MIDI bank and leaves host indices intact", "[daw][plugin-editor]") {
    ScopedJuceInitialiser_GUI gui;
    struct Mapping final : AudioParameterFloat {
        explicit Mapping(int i) :
                AudioParameterFloat(ParameterID("mapping" + String(i), 1),
                        "MIDI CC " + String(i / 130) + "|" + String(i % 130), 0.f, 1.f, 0.f) {}

        bool isAutomatable() const override { return false; }
    };

    PluginDescription type;
    type.pluginFormatName = "VST3";
    Probe processor(type);
    processor.addHostedParameter(std::make_unique<AudioParameterFloat>(
            ParameterID("depth", 1), "MIDI CC 0|0", 0.f, 1.f, 0.f));
    for (int i = 0; i < 2080; ++i) {
        processor.addHostedParameter(std::make_unique<Mapping>(i));
    }

    ParameterEditor editor(processor, fold, {});
    REQUIRE(findControl<Slider>(editor, "MIDI CC 0|0"));
    REQUIRE_FALSE(findControl<Slider>(editor, "MIDI CC 0|1"));
    auto* view = findControl<Viewport>(editor, {});
    REQUIRE(view);
    REQUIRE(view->getViewedComponent()->getHeight() <= view->getHeight());
    REQUIRE(processor.getParameters().size() == 2081);
    REQUIRE(processor.getParameters().getLast()->getParameterIndex() == 2080);
    REQUIRE(processor.getParameters().getLast()->getName(64) == "MIDI CC 15|129");
}

struct ProbeLevel final : AudioParameterFloat {
    explicit ProbeLevel(const String& initial) :
            AudioParameterFloat(ParameterID("level", 1), initial, NormalisableRange<float>(0.f, 1.f), 1.f)
        ,   title(initial) {}

    String getName(int length) const override { return title.substring(0, length); }
    String title;
};

class ProbeFormat final : public AudioPluginFormat {
public:
    int creations = 0;
    String getName() const override { return "Probe"; }
    void findAllTypesForFile(OwnedArray<PluginDescription>&, const String&) override {}
    bool fileMightContainThisPluginType(const String&) override { return true; }
    String getNameOfPluginFromIdentifier(const String& id) override { return id; }
    bool pluginNeedsRescanning(const PluginDescription&) override { return false; }
    bool doesPluginStillExist(const PluginDescription&) override { return true; }
    bool canScanForPlugins() const override { return false; }
    bool isTrivialToScan() const override { return true; }
    StringArray searchPathsForPlugins(const FileSearchPath&, bool, bool) override { return {}; }
    FileSearchPath getDefaultLocationsToSearch() override { return {}; }
    bool requiresUnblockedMessageThreadDuringCreation(const PluginDescription&) const override { return false; }
    void createPluginInstance(const PluginDescription& desc, double, int, PluginCreationCallback callback) override {
        ++creations;
        auto processor = std::make_unique<Probe>(desc);
        if (desc.isInstrument || desc.name == "Trim") {
            processor->addHostedParameterGroup(std::make_unique<AudioProcessorParameterGroup>("main", "Main", " ",
                    std::make_unique<ProbeLevel>(desc.isInstrument ? "Output" : "Trim"),
                    std::make_unique<AudioParameterBool>(ParameterID("meter", 1), "Meter", false,
                            AudioParameterBoolAttributes().withAutomatable(false))));
        }
        callback(std::move(processor), {});
    }
};

struct Fixture {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache { ".xml" };
    Catalog catalog { cache.getFile() };
    Tree project = newProject();
    std::shared_ptr<Engine> engine;

    ProbeFormat* probes = new ProbeFormat();

    Fixture() {
        catalog.formats.addFormat(probes);
    }

    Tree append(Tree track, String name) {
        PluginDescription desc;
        desc.name = desc.fileOrIdentifier = name;
        desc.pluginFormatName = "Probe";
        desc.uniqueId = name.hashCode();
        desc.isInstrument = name == "Step" || name == "Multi";
        catalog.plugins.addType(desc);
        Tree slot(desc.isInstrument ? "instrument" : "effect",
                { { "id", Uuid().toString() }, { "plugin", desc.createIdentifierString() } });
        track.appendChild(slot, nullptr);
        return slot;
    }

    Tree track(const String& id, Array<var> notes) {
        Tree lane("track", { { "id", id } });
        project.appendChild(lane, nullptr);
        append(lane, "Step");
        lane.appendChild(Tree("clip", { { "id", id + "-clip" }, { "startBeat", 0 },
                { "lengthBeats", 4 }, { "notes", notes } }), nullptr);
        return lane;
    }

    void load(int rate = 48000, int block = 128, bool offline = false) {
        REQUIRE(validate(project).wasOk());
        engine = std::make_shared<Engine>(rate, block, offline);
        bool ready = false;
        engine->load(project, catalog, [&] { ready = true; });
        for (int i = 0; !ready && i < 100; ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        REQUIRE(ready);
        REQUIRE(engine->errors.isEmpty());
        engine->seek(0, true);
    }

    AudioBuffer<float> process(int size) {
        AudioBuffer<float> buffer(2, size);
        engine->process(buffer);
        return buffer;
    }
};

var note(double beat, double duration) {
    return object({ { "beat", beat }, { "duration", duration }, { "pitch", 48 } });
}

TEST_CASE_METHOD(Fixture, "Effect drops preserve sparse positions, signal order and undo", "[daw][mix]") {
    const auto lane = track("a", {});
    const auto first = append(lane, "Delay");
    const auto second = append(lane, "Filter");
    const auto third = append(lane, "EQ");
    UndoManager undo;
    EditResult changes;
    auto move = [&](Tree slot, int index) {
        undo.beginNewTransaction();
        auto cmd = object({ { "type", "moveEffect" }, { "trackId", "a" },
                { "slotId", slot["id"] }, { "insertIndex", index } });
        REQUIRE(edit(project, cmd, undo, catalog, changes).wasOk());
        REQUIRE(changes.topology);
    };
    move(first, 2);
    REQUIRE(effectSlots(lane) == std::vector<Tree> { second, third, first });
    move(second, 4);
    REQUIRE(effectSlots(lane) == std::vector<Tree> { {}, third, first, {}, second });
    REQUIRE(lane.indexOf(first) < lane.indexOf(second));
    TemporaryFile saved(".amr");
    REQUIRE(saveProject(project, saved.getFile(), {}).wasOk());
    Tree restored;
    REQUIRE(readProject(saved.getFile(), restored).wasOk());
    const auto chain = effectSlots(find(restored, "a"));
    REQUIRE(chain.size() == 5);
    REQUIRE_FALSE(chain.front().isValid());
    REQUIRE(chain.back()["id"] == second["id"]);
    REQUIRE(undo.undo());
    REQUIRE(effectSlots(lane) == std::vector<Tree> { second, third, first });
    REQUIRE(undo.undo());
    REQUIRE(effectSlots(lane) == std::vector<Tree> { first, second, third });
}

TEST_CASE_METHOD(Fixture, "Waveform pixels follow the display scale and invalidate logical strips", "[daw][spectrum]") {
    track("a", { note(0., 1.) });
    load();
    SpectrumLane lane(*engine, "master", 120.);
    lane.setView(SignalMode::Waveform, false);
    Image image(Image::ARGB, 32, 94, true);
    Graphics g(image);
    g.addTransform(AffineTransform::scale(2.f));
    constexpr double pixel = 2048. / 24000.;
    lane.paint(g, { 0, 0, 16, 47 }, 0., pixel * 16);
    REQUIRE(lane.image(0., pixel, 16).getWidth() == 32);
    process(3072);
    lane.update();
    REQUIRE(lane.rasterize(0., pixel, 16).getBounds() == Rectangle<int>(0, 0, 1, 47));
    REQUIRE(lane.rasterize(0., pixel, 16).isEmpty());
}

TEST_CASE_METHOD(Fixture, "Live signal history reveals only the audible part of each pass", "[daw][spectrum]") {
    track("a", { note(0., 2.) });
    project.setProperty("loop", true, nullptr);
    project.setProperty("loopEnd", 0.5, nullptr);
    load(48000, 256);
    SpectrumLane master(*engine, "master", 120.);
    SpectrumLane channel(*engine, "a", 120.);
    master.setView(SignalMode::Waveform, false);
    channel.setView(SignalMode::Spectrum, false);

    auto advance = [&](int frames) {
        const auto position = engine->outputClock.positionAt(10. + frames / 48000., engine->position);
        master.update(position);
        channel.update(position);
    };
    auto visible = [](SpectrumLane& lane, int sample) {
        const auto& image = lane.image(0., 16. / 24000., 800);
        for (int y = 0; y < image.getHeight(); ++y) {
            if (image.getPixelAt(sample / 16, y).getAlpha() != 0) {
                return true;
            }
        }
        return false;
    };

    // Queue the next loop while the first pass is still waiting for output.
    engine->seek(0.25, true);
    AudioBuffer<float> block(2, 12000);
    engine->process(block, 10.);
    advance(-1);
    REQUIRE_FALSE(visible(master, 6000));
    advance(512);
    for (auto* lane : { &master, &channel }) {
        REQUIRE(visible(*lane, 6496));
        REQUIRE_FALSE(visible(*lane, 6512));
        REQUIRE_FALSE(visible(*lane, 0));
    }
    master.releaseImage();
    advance(800);
    REQUIRE(visible(master, 6784));
    REQUIRE_FALSE(visible(master, 6800));
    advance(6256);
    REQUIRE(visible(master, 9008));
    REQUIRE(visible(master, 240));
    REQUIRE_FALSE(visible(master, 256));
    engine->seek(0.45, false);
    advance(12000);
    REQUIRE(visible(master, 240));
    REQUIRE_FALSE(visible(master, 256));
    REQUIRE_FALSE(visible(master, 2048));
    REQUIRE(visible(master, 9008));
}

TEST_CASE_METHOD(Fixture, "Stop and return dim waveform history until audible replay", "[daw][spectrum]") {
    track("a", { note(0., 2.) });
    load();
    SpectrumLane lane(*engine, GENERATE(String("master"), String("a")), 120.);
    lane.setView(SignalMode::Waveform, false);
    auto update = [&](double time) {
        lane.update(engine->outputClock.positionAt(time, engine->position));
    };
    auto opacity = [&](int x) {
        const auto& image = lane.image(0., 256. / 24000., 32);
        int alpha = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            alpha = jmax(alpha, (int) image.getPixelAt(x, y).getAlpha());
        }
        return alpha;
    };

    AudioBuffer<float> block(2, 8192);
    engine->process(block, 10.);
    update(11.);
    const int live = opacity(1);
    REQUIRE(live > 0);
    REQUIRE(opacity(12) == live);
    engine->seek(0.5, true);
    update(12.);
    REQUIRE(opacity(1) == live);

    SECTION("Stop at the current beat") {
        engine->seek(0.5, false);
        update(13.);
        REQUIRE(opacity(1) < live / 2);
        engine->seek(0., true);
    }
    SECTION("Return during playback") {
        engine->seek(0., true);
    }
    engine->process(block, 14.);
    update(13.9);
    const int dimmed = opacity(1);
    REQUIRE(dimmed > 0);
    REQUIRE(dimmed < live / 2);
    lane.releaseImage();
    update(14. + 1024. / 48000.);
    REQUIRE(opacity(1) == live);
    REQUIRE(opacity(12) == dimmed);
}

TEST_CASE_METHOD(Fixture, "Channel edits dim queued audio until replay without affecting neighbours", "[daw][spectrum]") {
    auto a = track("a", { note(0., 1.) });
    track("b", { note(0., 1.) });
    load();
    SpectrumLane master(*engine, "master", 120.);
    SpectrumLane first(*engine, "a", 120.);
    SpectrumLane second(*engine, "b", 120.);
    constexpr double pixel = 1024. / 24000.;
    auto opacity = [&](SpectrumLane& lane, int x) {
        lane.update();
        const auto& image = lane.image(0., pixel, 16);
        int result = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            result = jmax(result, (int) image.getPixelAt(x, y).getAlpha());
        }
        return result;
    };
    process(8192);
    const int mixed = opacity(master, 0);
    REQUIRE(mixed > 0);
    {
        ProjectChanges edit(project);
        a.setProperty("pan", 0.25, nullptr);
        engine->refresh(project, &edit);
    }
    const int fresh = opacity(second, 0);
    REQUIRE(fresh > 0);
    const int stale = opacity(first, 0);
    REQUIRE(opacity(master, 0) < mixed / 2);
    REQUIRE(stale > 0);
    REQUIRE(stale < fresh / 2);
    first.releaseImage();
    REQUIRE(opacity(first, 0) == stale);
    engine->seek(0., true);
    process(3072);
    REQUIRE(opacity(first, 0) > stale);
    {
        ProjectChanges edit(project);
        a.setProperty("name", "Rename", nullptr);
        a.setProperty("colour", "ff335588", nullptr);
        engine->refresh(project, &edit);
    }
    REQUIRE(opacity(first, 0) > stale);
    {
        ProjectChanges edit(project);
        a.getChildWithName("clip").setProperty("notes", Array<var> { note(1., 1.) }, nullptr);
        engine->refresh(project, &edit);
    }
    REQUIRE(opacity(first, 0) <= stale);
    REQUIRE(opacity(second, 0) == fresh);
}

TEST_CASE_METHOD(Fixture, "Modulation alone survives JSON, trims and chases independent channels", "[daw][expression]") {
    auto lane = track("a", {});
    auto clip = lane.getChildWithName("clip");
    Phrase source;
    source.notes = { { 60, 90, 0., 1. }, { 64, 80, 0., 1. } };
    auto& curve = source.notes[0].expression.modulation[128];
    curve.points = { { 0, -1 }, { .5f, .5f, { { .7, .2 }, .4 } }, { 1, 0 } };
    source.notes[1].expression.modulation[17].points = { { 0, -.5f }, { 1, -.5f } };
    clip.setProperty("notes", JSON::parse(JSON::toString(events(source)["notes"])), nullptr);
    REQUIRE(validate(project).wasOk());
    REQUIRE(phrase(clip, 120.).notes[0].expression == source.notes[0].expression);
    REQUIRE(phrase(clip, 120.).notes[1].expression == source.notes[1].expression);
    const auto offline = SequenceNode::prepare(lane, 120., 48000., nullptr, false);
    REQUIRE(std::none_of(offline.begin(), offline.end(), [](const auto& event) {
        return event.message.isAftertouch();
    }));
    REQUIRE(std::any_of(offline.begin(), offline.end(), [](const auto& event) {
        return event.message.isNoteOn() && event.message.getNoteNumber() == 60 && !event.expressive;
    }));
    SequenceNode::Schedule schedule(SequenceNode::prepare(lane, 120., 48000.));
    size_t index = 0;
    const auto middle = schedule.before(24001, index);
    REQUIRE(middle.voices[1].values[128] == 96);
    REQUIRE(middle.voices[1].values[17] == -1);
    REQUIRE(middle.voices[2].values[17] == 32);
    REQUIRE(middle.voices[2].values[128] == -1);
    const auto end = schedule.before(48001, index);
    REQUIRE(end.voices[1].velocity == 0);
    REQUIRE(end.voices[1].values[128] == 64);
    clip.setProperty("offset", 1., nullptr);
    const auto trimmed = phrase(clip, 120.).notes[0].expression;
    REQUIRE(trimmed.modulation.at(128).pitchAt(trimmed.source(0.f)) == .5f);
    const auto invalid = events(source)["notes"];
    invalid[0]["expression"]["modulation"][0].getDynamicObject()->setProperty("target", 120);
    clip.setProperty("notes", invalid, nullptr);
    REQUIRE(validate(project).failed());
}

TEST_CASE_METHOD(Fixture, "PWM lead bends inherit track modulation unless the note overrides it", "[daw][expression]") {
    auto lane = track("a", {});
    auto clip = lane.getChildWithName("clip");
    Phrase source;
    source.tempoBpm = 130.;
    const double beat = 60. / source.tempoBpm;
    source.notes = { { 53, 101, 0., .75 * beat }, { 36, 83, .25 * beat, .75 * beat },
            { 29, 83, .5 * beat, beat } };
    source.notes[0].expression.points = { { 0, 0 }, { .36827725f, -2 }, { 1, .2147143f } };
    source.notes[2].expression.modulation[1].points = { { 0, -1 }, { 1, -1 } };
    clip.setProperty("notes", events(source)["notes"], nullptr);
    auto prepared = SequenceNode::prepare(lane, 130., 48000.);
    prepared.insert(prepared.begin(), { 0, MidiMessage::controllerEvent(1, 1, 127) });
    const auto next = std::lower_bound(prepared.begin(), prepared.end(), 13000,
            [](const auto& e, int sample) { return e.at < sample; });
    prepared.insert(next, { 13000, MidiMessage::controllerEvent(1, 1, 92) });
    SequenceNode::Schedule schedule(std::move(prepared));
    Timeline clock { GENERATE(0, 12000), 15000, true, false };
    clock.pitchOffset = 3;
    SequenceNode node(clock, 1);
    node.replace(schedule, false);
    AudioBuffer<float> block(2, clock.frames);
    MidiBuffer midi;
    node.processBlock(block, midi);
    std::array<int, 4> wheel { -1, -1, -1, -1 };
    bool bent = false;
    int attacks = 0;
    for (const auto e : midi) {
        const auto m = e.getMessage();
        const int ch = m.getChannel();
        REQUIRE(ch <= 3);
        if (m.isControllerOfType(1)) {
            wheel[ch] = m.getControllerValue();
            if (ch == 3) {
                REQUIRE(wheel[ch] == 0);
            }
        } else if (m.isNoteOn()) {
            REQUIRE(wheel[ch] == (ch == 3 ? 0 : 127));
            if (ch == 2) {
                REQUIRE(m.getNoteNumber() == 56);
            }
            ++attacks;
        } else if (m.isPitchWheel() && m.getPitchWheelValue() < 8192) {
            REQUIRE(ch == 2);
            bent = true;
        }
    }
    REQUIRE(attacks == 3);
    REQUIRE(bent);
    REQUIRE(wheel[1] == 92);
    REQUIRE(wheel[2] == 92);
    REQUIRE(wheel[3] == 0);
}

TEST_CASE_METHOD(Fixture, "Note expression survives edits and isolates held pitches across seeks", "[daw][expression]") {
    auto lane = track("a", {});
    lane.setProperty("channel", 3, nullptr);
    auto clip = lane.getChildWithName("clip");
    Phrase source;
    source.notes = { { 60, 90, 0., 1. }, { 64, 80, 0., 1. }, { 67, 70, 0., 1. } };
    source.notes[0].expression.points = { { 0.f, 0.f }, { .5f, 0.f }, { .9f, 2.f }, { 1.f, 2.f } };
    source.notes[1].expression.points = { { 0.f, 0.f, { { .6, .1 }, .4 } }, { .5f, -1.f }, { 1.f, 0.f } };
    clip.setProperty("notes", events(source)["notes"], nullptr);
    REQUIRE(validate(project).wasOk());
    const auto restored = phrase(clip, 120.);
    REQUIRE(restored.notes[0].expression == source.notes[0].expression);
    REQUIRE(restored.notes[1].expression == source.notes[1].expression);

    SequenceNode::Schedule schedule(SequenceNode::prepare(lane, 120., 48000.));
    size_t index = 0;
    const auto early = schedule.before(9601, index);
    const auto expected = source.notes[1].expression.pitchAt(.2f);
    REQUIRE(early.voices[1].wheel == 8192 + roundToInt(expected * 4096.f));
    REQUIRE(early.voices[1].wheel > 8192 - roundToInt(.4f * 4096.f));
    const auto middle = schedule.before(24001, index);
    REQUIRE(middle.notes[67] == 70);
    REQUIRE(middle.voices[0].velocity == 90);
    REQUIRE(middle.voices[1].wheel == 4096);
    REQUIRE(schedule.before(47000, index).voices[0].wheel == 16383);
    const auto end = schedule.before(48001, index);
    REQUIRE(end.voices[0].velocity == 0);
    REQUIRE(end.voices[0].wheel == 8192);
    REQUIRE(end.voices[1].wheel == 8192);
    clip.setProperty("offset", 1., nullptr);
    const auto trimmed = phrase(clip, 120.).notes[1].expression;
    REQUIRE(trimmed.pitchAt(trimmed.source(0.f)) == -1.f);
}

TEST_CASE_METHOD(Fixture, "Touching and overlapping notes retrigger at each distinct onset", "[daw][retrigger]") {
    auto second = note(5.75, .5);
    second.getDynamicObject()->setProperty("velocity", 73);
    auto lane = track("a", { note(5., .75), second, note(6.125, .5) });
    lane.getChildWithName("clip").setProperty("lengthBeats", 8., nullptr);
    SequenceNode::ClipCache cache;
    for (double rate : { 44100., 48000. }) {
        const auto events = SequenceNode::prepare(lane, 140., rate, &cache);
        REQUIRE(events.size() == 6);
        REQUIRE(events[0].message.isNoteOn());
        REQUIRE(events[2].message.getVelocity() == 73);
        for (int i : { 1, 3 }) {
            const auto onset = std::llround((i == 1 ? 5.75 : 6.125) * rate * 60 / 140);
            REQUIRE(events[i].at == onset);
            REQUIRE(events[i].message.isNoteOff());
            REQUIRE(events[i + 1].at == onset);
            REQUIRE(events[i + 1].message.isNoteOn());
        }
        REQUIRE(events.back().at == std::llround(6.625 * rate * 60 / 140));
        REQUIRE(events.back().message.isNoteOff());
    }
}

TEST_CASE_METHOD(Fixture, "Seeks, overlapping pitches and tempo changes keep sample offsets", "[daw]") {
    track("a", { note(0.25, 0.5), note(0.5, 0.5) });
    load(44100, 127);
    auto output = process(22051);
    REQUIRE(output.getSample(0, 5512) == 0.f);
    REQUIRE(output.getSample(0, 5513) == 1.f);
    REQUIRE(output.getMagnitude(0, 22051) == 1.f);
    REQUIRE(output.getSample(0, 22049) == 1.f);
    REQUIRE(output.getSample(0, 22050) == 0.f);
    engine->seek(0.8, true);
    REQUIRE(process(1).getSample(0, 0) == 1.f);
    project.setProperty("tempo", 60., nullptr);
    engine->refresh(project);
    engine->seek(0., true);
    auto slower = process(11026);
    REQUIRE(slower.getSample(0, 11024) == 0.f);
    REQUIRE(slower.getSample(0, 11025) == 1.f);
}

TEST_CASE_METHOD(Fixture, "A loop wraps mid-block without hanging or doubling notes", "[daw]") {
    track("a", { note(0, 0.125), note(0.25, 1) });
    project.setProperty("loop", true, nullptr);
    project.setProperty("loopEnd", 0.5, nullptr);
    load();
    engine->seek(0.499, true);
    AudioBuffer<float> output(2, 3200);
    engine->process(output, 5.);
    REQUIRE(engine->outputClock.at(5. + 23. / 48000., -1.) > 0.499);
    REQUIRE(engine->outputClock.at(5. + 25. / 48000., -1.) < 0.001);
    REQUIRE(output.getMagnitude(0, 3200) == 1.f);
    REQUIRE(output.getSample(0, 3023) == 1.f);
    REQUIRE(output.getSample(0, 3024) == 0.f);
    engine->seek(0.05, false);
    REQUIRE(process(128).getMagnitude(0, 128) == 0.f);
}

TEST_CASE_METHOD(Fixture, "Render reports count corrupt and clipped samples before writing", "[daw]") {
    auto lane = track("a", { note(0., 2.) });
    append(lane, "Overload");
    TemporaryFile file(".wav");
    // One full block and a short final block. Both channels otherwise contain unity.
    Render render(project, object({ { "path", file.getFile().getFullPathName() },
            { "endBeat", 150. / 24000. }, { "tailSeconds", 0. }, { "blockSize", 128 } }));
    render.begin(catalog);
    for (int i = 0; !render.finished() && i < 200; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
    const auto status = render.status();
    REQUIRE(status["status"].toString() == "done");
    const auto report = status["report"];
    REQUIRE((int) report["nonFinite"] == 4);
    REQUIRE((int) report["clipped"] == 4);
    REQUIRE((double) report["peak"] == 2.);
    REQUIRE(std::abs((double) report["rms"] - std::sqrt(308. / 300.)) < 1.e-8);
}

TEST_CASE_METHOD(Fixture, "Parallel tracks align with reported insert latency", "[daw]") {
    auto a = track("a", { note(0, 1.) });
    append(a, "Delay");
    track("b", { note(0, 1.) });
    load(48000, 512, true);
    auto output = process(256);
    REQUIRE(engine->latency() == 7);
    REQUIRE(output.getMagnitude(0, 7) == 0.f);
    REQUIRE(output.getSample(0, 7) == 2.f);
}

TEST_CASE_METHOD(Fixture, "Worker instruments match serial playback and flat export", "[daw][render-pool]") {
    auto key = track("key", { note(0, .035) });
    auto pad = track("pad", { note(0, 1.) });
    append(key, "Delay");
    auto trim = append(pad, "Trim");
    UndoManager undo;
    EditResult changes;
    auto automate = object({ { "type", "createAutomationClip" }, { "trackId", "pad" },
            { "slotId", trim["id"] }, { "parameterId", "level" }, { "startBeat", 0. }, { "lengthBeats", 1. } });
    REQUIRE(edit(project, automate, undo, catalog, changes).wasOk());
    auto lane = find(pad, changes.id);
    lane.setProperty("cc", Array<var> { controlEvent({ laneOf(lane), 63, 0. }, 0.) }, nullptr);
    auto duck = object({ { "type", "addConnection" }, { "trackId", "pad" }, { "connection", "duck" },
            { "peerId", "key" }, { "attack", 0. } });
    REQUIRE(edit(project, duck, undo, catalog, changes).wasOk());
    append(pad, "Double");
    for (auto id : { "key", "pad" }) {
        auto send = object({ { "type", "addConnection" }, { "trackId", id }, { "connection", "send" } });
        REQUIRE(edit(project, send, undo, catalog, changes).wasOk());
    }
    append(find(project, "master"), "Delay");
    const bool offline = GENERATE(false, true);
    project.setProperty("loop", !offline, nullptr);
    project.setProperty("loopEnd", .125, nullptr);
    load(48000, 128, offline);
    auto reference = engine;
    load();
    REQUIRE(engine->latency() == 14);

    RenderPool pool;
    pool.addWorker(std::make_unique<TestWorker>(pool));
    const auto caller = Thread::getCurrentThreadId();
    WaitableEvent workerRendered;
    bool overlapped = false;
    for (auto track : { key, pad }) {
        auto* synth = dynamic_cast<Probe*>(engine->plugin(instrumentSlot(track)["id"]));
        REQUIRE(synth);
        synth->onProcess = [&] {
            if (Thread::getCurrentThreadId() == caller) {
                overlapped = workerRendered.wait(1000);
            } else {
                workerRendered.signal();
            }
        };
    }
    auto compare = [&](int frames) {
        AudioBuffer<float> expected(2, frames);
        AudioBuffer<float> actual(2, frames);
        reference->process(expected);
        engine->process(actual, 0., &pool);
        REQUIRE(expected.getMagnitude(0, frames) > 0.f);
        for (int ch = 0; ch < 2; ++ch) {
            const auto* samples = expected.getReadPointer(ch);
            const auto diff = std::mismatch(samples, samples + frames, actual.getReadPointer(ch));
            if (diff.first != samples + frames) {
                const int offset = (int) (diff.first - samples);
                CAPTURE(frames, ch, offset, *diff.first, *diff.second);
                FAIL("Different samples");
            }
        }
    };
    compare(128);
    REQUIRE(overlapped);
    for (auto track : { key, pad }) {
        dynamic_cast<Probe*>(engine->plugin(instrumentSlot(track)["id"]))->onProcess = {};
    }
    compare(2345);
    trim.setProperty("bypass", true, nullptr);
    reference->refresh(project);
    engine->refresh(project);
    compare(1407);
    engine->prepareOutput(project, 44100., 256);
    reference->prepareOutput(project, 44100., 256);
    compare(701);
    if (!offline) {
        for (auto* mixer : { engine.get(), reference.get() }) {
            mixer->setLowLatency(true);
            mixer->audition("pad", 64);
        }
        REQUIRE(engine->latency() == 0);
        REQUIRE(engine->skippedEffects() == 2);
        compare(777);
    }
}

TEST_CASE_METHOD(Fixture, "Monitoring removes insert compensation only from live playback", "[daw]") {
    auto a = track("a", { note(0, 1.) });
    auto delay = append(a, "Delay");
    append(a, "Double");
    append(find(project, "master"), "Delay");
    track("b", { note(0, 1.) });
    load();
    REQUIRE(engine->latency() == 14);
    AudioBuffer<float> buffer(2, 128);
    engine->process(buffer, 1.);
    REQUIRE(engine->outputClock.at(1. + 7. / 48000., -1.) == 0.);
    REQUIRE(engine->outputClock.at(1. + 20. / 48000., -1.) > 0.);
    auto* original = engine->plugin(delay["id"]);
    engine->setLowLatency(true);
    REQUIRE(engine->latency() == 0);
    REQUIRE(engine->skippedEffects() == 2);
    REQUIRE(process(128).getSample(0, 0) == 3.f);
    REQUIRE_FALSE((bool) delay["bypass"]);
    REQUIRE(engine->plugin(delay["id"]) == original);
    original->setLatencySamples(0);
    engine->refreshLatency();
    REQUIRE(engine->skippedEffects() == 1);
    original->setLatencySamples(7);
    engine->setLowLatency(false);
    REQUIRE(engine->latency() == 14);
    REQUIRE(process(128).getSample(0, 64) == 3.f);
    load(48000, 128, true);
    engine->setLowLatency(true);
    REQUIRE(engine->latency() == 14);
    REQUIRE(process(128).getMagnitude(0, 14) == 0.f);
}

TEST_CASE_METHOD(Fixture, "Track automation mixes a CC-blind instrument live and offline", "[daw][mix]") {
    auto lane = track("a", { note(0, 4.) });
    auto add = [&](int target, int first, int last) {
        auto clip = automationClip(target, 1., 1.);
        clip.setProperty("cc", Array<var> { controlEvent({ target, first, 0. }, 0.),
                controlEvent({ target, last, 0. }, 1.) }, nullptr);
        lane.appendChild(clip, nullptr);
    };
    add(trackVolume, 0, 127);
    add(trackPan, 64, 127);
    add(7, 32, 32);
    bool sentVolumeCC = false;
    for (auto& event : SequenceNode::prepare(lane, 120., 48000.)) {
        if (event.message.isController()) {
            REQUIRE(event.message.getControllerNumber() == 7);
            sentVolumeCC = true;
        }
    }
    REQUIRE(sentVolumeCC);
    for (bool offline : { false, true }) {
        load(48000, 128, offline);
        REQUIRE(process(64).getSample(0, 0) == 1.f);
        engine->seek(1. - 23. / 24000., true);
        const auto entry = process(64);
        REQUIRE(entry.getSample(1, 22) == 1.f);
        REQUIRE(entry.getSample(1, 23) == 0.f);
        engine->seek(1.5, true);
        const auto middle = process(63);
        REQUIRE(approximatelyEqual(middle.getSample(1, 0), 0.5f));
        REQUIRE(approximatelyEqual(middle.getSample(0, 0), 0.25f));
        REQUIRE(middle.getSample(1, 62) > middle.getSample(1, 0));
        engine->seek(3., true);
        const auto held = process(64);
        REQUIRE(held.getSample(0, 0) == 0.f);
        REQUIRE(held.getSample(1, 0) == 1.f);
        engine->monitor("a", trackPan, 0, trackVolume, 64);
        const auto touched = process(64);
        REQUIRE(touched.getSample(0, 0) == 64.f / 127.f);
        REQUIRE(touched.getSample(1, 0) == 0.f);
        engine->monitor("a", trackPan, -1);
        REQUIRE(process(64).getSample(1, 0) == 1.f);
    }
}

TEST_CASE_METHOD(Fixture, "Insert order, bypass, pan, solo and mute affect the final mix", "[daw]") {
    auto a = track("a", { note(0, 1.) });
    append(a, "Add");
    auto twice = append(a, "Double");
    auto b = track("b", { note(0, 1.) });
    load();
    REQUIRE(process(64).getSample(0, 0) == 5.f);
    engine->previewMix("a", 0.f, 1.f);
    REQUIRE(process(64).getSample(0, 0) == 1.f);
    REQUIRE_FALSE(a.hasProperty("pan"));
    ProjectChanges changes(project);
    twice.setProperty("bypass", true, nullptr);
    a.setProperty("pan", 1., nullptr);
    engine->refresh(project, &changes);
    auto panned = process(64);
    REQUIRE(panned.getSample(0, 0) == 1.f);
    REQUIRE(panned.getSample(1, 0) == 3.f);
    b.setProperty("solo", true, nullptr);
    engine->refresh(project, &changes);
    REQUIRE(process(64).getSample(1, 0) == 1.f);
    b.setProperty("mute", true, nullptr);
    engine->refresh(project, &changes);
    REQUIRE(process(64).getMagnitude(0, 64) == 0.f);
}

static var run(Session& session, const var& command) {
    const auto reply = session.dispatch(command);
    INFO(reply["message"].toString().toStdString());
    REQUIRE((bool) reply["ok"]);
    return reply["data"];
}

static void waitForGraph(Session& session) {
    for (int i = 0; session.busy() && i < 100; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
    REQUIRE_FALSE(session.busy());
    REQUIRE(session.audio().errors.isEmpty());
}

TEST_CASE_METHOD(Fixture, "Audition isolates hosted state, chases MIDI and discards obsolete loads",
        "[daw][history][audition]") {
    TemporaryFile library;
    const ScopeGuard cleanup { [&] { library.getFile().deleteRecursively(); } };
    Session session(catalog, {}, library.getFile());
    const auto plugin = append(project, "Step")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "slotId", "synth" }, { "plugin", plugin } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "riff" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
    auto* live = dynamic_cast<Probe*>(session.audio().plugin("synth"));
    REQUIRE(live);
    live->preset = MemoryBlock("saved", 5);
    const auto saved = run(session, object({ { "type", "createVersion" }, { "name", "Original" } }));
    const auto version = object({ { "revisionId", saved["revisionId"] } });
    run(session, object({ { "type", "setPitchOffset" }, { "pitchOffset", 7 } }));
    const auto log = run(session, object({ { "type", "inspectEditHistory" } }));
    const auto edit = object({ { "editId", log["entries"].getArray()->getLast()["id"] } });
    live->preset = MemoryBlock("live", 4);
    session.audio().seek(1., true);
    bool stale = false;
    session.auditionHistory(version, [&](String) { stale = true; });
    REQUIRE(&session.transport() == &session.audio());
    String status;
    const auto check = [&](const var& point, const MemoryBlock& state, int pitch) {
        status = "waiting";
        session.auditionHistory(point, [&](String error) { status = error; });
        for (int i = 0; status == "waiting" && i < 100; ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        INFO(status.toStdString());
        REQUIRE(status.isEmpty());
        auto* copy = dynamic_cast<Probe*>(session.transport().plugin("synth"));
        REQUIRE(copy);
        REQUIRE(copy != live);
        REQUIRE(copy->preset == state);
        AudioBuffer<float> block(2, 64);
        static_cast<AudioSource&>(session).getNextAudioBlock({ &block, 0, 64 });
        REQUIRE(copy->lastNote == pitch);
        REQUIRE(block.getSample(0, 0) == 1.f);
        REQUIRE_FALSE(stale);
    };
    check(edit, live->preset, 55);
    check(version, MemoryBlock("saved", 5), 48);

    run(session, object({ { "type", "editNotes" }, { "clipId", "riff" },
            { "edits", Array<var> { object({ { "index", 0 }, { "pitch", 51 } }) } } }));
    const auto entries = run(session, object({ { "type", "inspectEditHistory" } }))["entries"];
    const auto source = object({ { "editId", entries.getArray()->getLast()["id"] } });
    run(session, object({ { "type", "undo" } }));
    const auto proposal = run(session, object({ { "type", "previewMidiTransfer" },
            { "clipId", "riff" }, { "from", version }, { "to", source } }));
    REQUIRE(proposal.hasProperty("proposalId"));
    check(object({ { "proposalId", proposal["proposalId"] } }), live->preset, 58);
    REQUIRE((int) locate(session.project(), "riff")["notes"][0]["pitch"] == 48);
    REQUIRE(*locate(session.project(), "synth")["state"].getBinaryData() == MemoryBlock("saved", 5));
    REQUIRE(live->preset == MemoryBlock("live", 4));
    session.endHistoryAudition();
    session.auditionHistory(edit, [&](String) { stale = true; });
    session.endHistoryAudition();
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    REQUIRE_FALSE(stale);
    REQUIRE(session.transport().plugin("synth") == live);
    REQUIRE(session.playRequested());
}

TEST_CASE_METHOD(Fixture, "Audition reschedules moved clips on the two detached instruments",
        "[daw][history][audition]") {
    TemporaryFile library;
    const ScopeGuard cleanup { [&] { library.getFile().deleteRecursively(); } };
    Session session(catalog, {}, library.getFile());
    const auto plugin = append(project, "Step")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "slotId", "synth" }, { "plugin", plugin } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "riff" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
    for (int beat : { 8, 16, 24, 32 }) {
        run(session, object({ { "type", "moveClip" }, { "clipId", "riff" }, { "startBeat", beat } }));
    }
    const auto entries = run(session, object({ { "type", "inspectEditHistory" } }))["entries"];
    auto* live = dynamic_cast<Probe*>(session.audio().plugin("synth"));
    REQUIRE(live);
    live->preset = MemoryBlock("a", 1);
    const int initial = probes->creations;
    const auto listen = [&](int i) {
        String status = "loading";
        session.auditionHistory(object({ { "editId", entries[i + 2]["id"] } }), [&](String error) { status = error; });
        for (int n = 0; n < 100 && status == "loading"; ++n) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        REQUIRE(status.isEmpty());
        REQUIRE(session.transport().plugin("synth") != live);
        const auto at = [&](double beat) {
            session.transport().seek(beat, true);
            AudioBuffer<float> buffer(2, 64);
            static_cast<AudioSource&>(session).getNextAudioBlock({ &buffer, 0, 64 });
            return buffer.getMagnitude(0, 64);
        };
        REQUIRE(at(8 * i + 1.) == 1.f);
        REQUIRE(at(8 * i + 5.) == 0.f);
        REQUIRE((int) locate(session.project(), "riff")["startBeat"] == 32);
    };
    for (int i : { 0, 1, 2, 3, 2 }) {
        listen(i);
    }
    REQUIRE(probes->creations == initial + 2);
    live->preset = MemoryBlock("b", 1);
    listen(4);
    REQUIRE(probes->creations == initial + 3);
    REQUIRE(dynamic_cast<Probe*>(session.transport().plugin("synth"))->preset == live->preset);
    session.endHistoryAudition();
}

TEST_CASE_METHOD(Fixture, "Variations restore shared instrument state and stereo returns together", "[daw][multi][history]") {
    TemporaryFile library;
    const ScopeGuard cleanup { [&] { library.getFile().deleteRecursively(); } };
    Session session(catalog, {}, library.getFile());
    const auto synth = append(project, "Multi")["plugin"];
    for (String id : { "a", "b" }) {
        run(session, object({ { "type", "addTrack" }, { "trackId", id } }));
    }
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" },
            { "slotId", "rack" }, { "plugin", synth } }));
    waitForGraph(session);
    const auto route = [&](int pair) {
        run(session, object({ { "type", "routeInstrument" }, { "trackId", "b" },
                { "slotId", "rack" }, { "channel", 2 }, { "outputPair", pair } }));
        waitForGraph(session);
    };
    const auto verify = [&](const String& name, int pair, const MemoryBlock& state) {
        run(session, object({ { "type", "switchVariation" }, { "name", name } }));
        waitForGraph(session);
        auto a = find(session.project(), "a");
        auto b = find(session.project(), "b");
        REQUIRE(instrumentSlot(a) == instrumentSlot(b));
        REQUIRE(session.project().getChildWithName("instruments").getNumChildren() == 1);
        REQUIRE((int) b["outputPair"] == pair);
        auto* plugin = dynamic_cast<Probe*>(session.audio().plugin("rack"));
        REQUIRE(plugin);
        REQUIRE(plugin->preset == state);
    };
    route(2);
    auto* plugin = dynamic_cast<Probe*>(session.audio().plugin("rack"));
    REQUIRE(plugin);
    plugin->preset = MemoryBlock("dry", 3);
    run(session, object({ { "type", "createVariation" }, { "name", "Wide" } }));
    plugin->preset = MemoryBlock("wide", 4);
    route(3);
    verify("Main", 2, MemoryBlock("dry", 3));
    verify("Wide", 3, MemoryBlock("wide", 4));
}

TEST_CASE_METHOD(Fixture, "Shared MIDI routes retain one instrument and isolate stereo strips", "[daw][multi]") {
    Session session(catalog);
    const auto synth = append(project, "Multi")["plugin"];
    const auto fx = append(project, "Double")["plugin"];
    auto route = [](String id, int channel, int pair) {
        return object({ { "type", "routeInstrument" }, { "trackId", id }, { "slotId", "rack" },
                { "channel", channel }, { "outputPair", pair } });
    };
    for (String id : { "a", "b", "c" }) {
        run(session, object({ { "type", "addTrack" }, { "trackId", id } }));
        run(session, object({ { "type", "createClip" }, { "trackId", id }, { "startBeat", 0 },
                { "lengthBeats", 4 }, { "notes", Array<var> { note(0, 1) } } }));
    }
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" },
            { "slotId", "rack" }, { "plugin", synth } }));
    waitForGraph(session);
    auto* instance = dynamic_cast<Probe*>(session.audio().plugin("rack"));
    REQUIRE(instance);
    instance->preset = MemoryBlock("shared", 6);
    run(session, route("b", 2, 2));
    waitForGraph(session);
    run(session, route("c", 16, 3));
    waitForGraph(session);
    for (auto bad : { route("b", 17, 2), route("b", 0, 2), route("c", 3, 2), route("b", 2, 0) }) {
        REQUIRE_FALSE((bool) session.dispatch(bad)["ok"]);
    }
    run(session, object({ { "type", "addEffect" }, { "trackId", "b" }, { "plugin", fx } }));
    waitForGraph(session);
    REQUIRE(session.audio().plugin("rack") == instance);
    run(session, object({ { "type", "setPan" }, { "trackId", "a" }, { "pan", -1. } }));
    run(session, object({ { "type", "setPan" }, { "trackId", "b" }, { "pan", 1. } }));
    run(session, object({ { "type", "setMute" }, { "trackId", "c" }, { "mute", true } }));
    auto& audio = session.audio();
    audio.seek(0., true);
    AudioBuffer<float> block(2, 128);
    audio.process(block);
    REQUIRE(instance->starts == 3);
    REQUIRE(block.getSample(0, 64) == 1.f);
    REQUIRE(block.getSample(1, 64) == 4.f);
    audio.setLowLatency(true);
    run(session, object({ { "type", "createAutomationClip" }, { "trackId", "b" },
            { "controller", trackVolume }, { "startBeat", 0. }, { "lengthBeats", 1. },
            { "cc", Array<var> { controlEvent({ trackVolume, 0, 0. }, 0.) } } }));
    audio.process(block);
    REQUIRE(block.getSample(0, 64) == 1.f);
    REQUIRE(block.getSample(1, 64) == 0.f);
    run(session, object({ { "type", "setMute" }, { "trackId", "c" }, { "mute", false } }));
    run(session, object({ { "type", "setSolo" }, { "trackId", "c" }, { "solo", true } }));
    run(session, object({ { "type", "setTrackGain" }, { "trackId", "c" }, { "gain", -20. } }));
    audio.process(block);
    REQUIRE(std::abs(block.getSample(0, 64) - 1.6f) < 0.0001f);
    REQUIRE(block.getSample(0, 64) == block.getSample(1, 64));

    run(session, object({ { "type", "deleteTrack" }, { "trackId", "a" } }));
    waitForGraph(session);
    REQUIRE(session.audio().plugin("rack") == instance);
    TemporaryFile file(".amr");
    run(session, object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    Tree restored;
    REQUIRE(readProject(file.getFile(), restored).wasOk());
    auto slot = instrumentSlot(find(restored, "b"));
    REQUIRE(slot == instrumentSlot(find(restored, "c")));
    REQUIRE(slot["state"].getBinaryData());
    REQUIRE(*slot["state"].getBinaryData() == instance->preset);
    REQUIRE(restored.getChildWithName("instruments").getNumChildren() == 1);
    find(restored, "b").setProperty("instrumentId", "missing", nullptr);
    REQUIRE(validate(restored).failed());
    for (String id : { "b", "c" }) {
        run(session, object({ { "type", "deleteTrack" }, { "trackId", id } }));
        waitForGraph(session);
    }
    REQUIRE_FALSE(session.audio().plugin("rack"));
    run(session, object({ { "type", "undo" } }));
    waitForGraph(session);
    auto* recovered = dynamic_cast<Probe*>(session.audio().plugin("rack"));
    REQUIRE(recovered);
    REQUIRE(recovered->preset == MemoryBlock("shared", 6));
}

TEST_CASE_METHOD(Fixture, "Track and editor menus route hosted curves by slot across reloads", "[daw][plugin-automation]") {
    Session session(catalog);
    auto source = track("seed", {});
    const auto synth = source.getChildWithName("instrument")["plugin"];
    const auto trim = append(source, "Trim")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "slotId", "synth" }, { "plugin", synth } }));
    waitForGraph(session);
    for (String id : { "first", "second", "masterFX" }) {
        run(session, object({ { "type", "addEffect" }, { "trackId", id == "masterFX" ? "master" : "a" },
                { "slotId", id }, { "plugin", trim } }));
        waitForGraph(session);
    }
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 2. },
            { "lengthBeats", 4. }, { "notes", Array<var> { note(0., 4.) } } }));
    Workspace view(session);
    view.setSize(1280, 780);
    run(session, object({ { "type", "openPluginEditor" }, { "slotId", "second" } }));
    auto& desktop = Desktop::getInstance();
    TextButton* automate = nullptr;
    for (int i = 0; i < desktop.getNumComponents(); ++i) {
        if (auto* window = dynamic_cast<EditorWindow*>(desktop.getComponent(i))) {
            automate = findControl<TextButton>(*window, "Automate");
            REQUIRE(automate);
            REQUIRE(automate->isShowing());
            REQUIRE(automate->getWidth() >= 70);
            findControl<TextButton>(*window, "Strata")->onClick();
            REQUIRE(automate->isShowing());
            automate->onClick();
            REQUIRE(Component::getCurrentlyModalComponent());
            PopupMenu::dismissAllActiveMenus();
            MessageManager::getInstance()->runDispatchLoopUntil(20);
            break;
        }
    }
    REQUIRE(automate);
    auto owner = find(session.project(), "a");
    auto choose = [&](Tree target, String name) {
        auto menu = session.parameterMenu(target);
        PopupMenu::MenuItemIterator it(menu, true);
        std::function<void()> select;
        StringArray labels;
        while (it.next()) {
            labels.add(it.getItem().text);
            if (it.getItem().text == name) {
                select = it.getItem().action;
            }
        }
        REQUIRE_FALSE(labels.contains("Meter"));
        REQUIRE(labels.contains("Main"));
        if (target == owner) {
            REQUIRE(labels.contains("Step"));
            REQUIRE(labels.contains("FX 1  Trim"));
            REQUIRE(labels.contains("FX 2  Trim"));
            REQUIRE(labels.contains("Other CC"));
        }
        REQUIRE(select);
        select();
        MessageManager::getInstance()->runDispatchLoopUntil(15);
        return locate(session.project(), session.selection());
    };
    const auto output = choose(owner, "Output");
    REQUIRE(output["slotId"].toString() == "synth");
    REQUIRE(output["parameterId"].toString() == "level");
    REQUIRE((double) output["startBeat"] == 2.);
    REQUIRE((double) output["lengthBeats"] == 4.);
    const auto fx = choose(find(owner, "second"), "Trim");
    REQUIRE(fx["slotId"].toString() == "second");
    REQUIRE(isParameterLane(laneOf(fx)));
    REQUIRE(laneOf(fx) != laneOf(output));
    REQUIRE(choose(owner, "Trim") == fx);
    auto* insert = session.audio().plugin("second");
    auto& gain = dynamic_cast<ProbeLevel&>(*insert->getParameters()[0]);
    const auto revision = session.revision();
    gain.title = "Bow Pressure";
    insert->updateHostDisplay(AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
    session.flushPluginEdits();
    REQUIRE(session.revision() == revision);
    REQUIRE(controllerLabel(laneOf(fx), false, owner).startsWith("Bow Pressure"));
    REQUIRE(controllerLabel(laneOf(output), false, owner).startsWith("Output"));
    REQUIRE(choose(find(owner, "second"), "Bow Pressure") == fx);
    REQUIRE(fx["parameterId"].toString() == "level");
    REQUIRE(fx["slotId"].toString() == "second");

    const auto master = choose(locate(session.project(), "masterFX"), "Trim");
    REQUIRE(master.getParent().hasType("master"));
    run(session, object({ { "type", "undo" } }));
    REQUIRE_FALSE(master.getParent().isValid());
    run(session, object({ { "type", "redo" } }));
    REQUIRE(master.getParent().isValid());

    const auto cc = laneOf(fx);
    run(session, object({ { "type", "setCCLane" }, { "clipId", fx["id"] },
            { "cc", Array<var> { controlEvent({ cc, 0, 0. }, 0.), controlEvent({ cc, 127, 0. }, 2.) } } }));
    auto& live = session.audio();
    live.seek(3., true);
    AudioBuffer<float> block(2, 128);
    live.process(block);
    REQUIRE(std::abs(block.getSample(0, 0) - 0.5f) < 0.001f);
    REQUIRE(live.plugin("first")->getParameters()[0]->getValue() == 1.f);
    REQUIRE(live.plugin("synth")->getParameters()[0]->getValue() == 1.f);
    live.monitor("a", cc, 0);
    live.process(block);
    REQUIRE(block.getSample(0, 0) == 0.f);
    live.monitor("a", cc, -1);
    live.process(block);
    REQUIRE(block.getSample(0, 0) > 0.5f);

    run(session, object({ { "type", "moveEffect" }, { "trackId", "a" }, { "slotId", "second" }, { "insertIndex", 0 } }));
    waitForGraph(session);
    TemporaryFile file(".amr");
    REQUIRE(saveProject(session.project(), file.getFile(), {}).wasOk());
    REQUIRE(readProject(file.getFile(), project).wasOk());
    load(44100, 256, true);
    engine->seek(3., true);
    REQUIRE(std::abs(process(256).getSample(0, 0) - 0.5f) < 0.001f);
    REQUIRE(engine->plugin("first")->getParameters()[0]->getValue() == 1.f);

    session.flushPluginEdits();
    REQUIRE(controllerLabel(cc, false, owner).startsWith("Trim"));
    auto* restored = session.audio().plugin("second");
    dynamic_cast<ProbeLevel&>(*restored->getParameters()[0]).title = "Rosin";
    restored->updateHostDisplay(AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
    run(session, object({ { "type", "removeEffect" }, { "trackId", "a" }, { "slotId", "second" } }));
    waitForGraph(session);
    session.audio().seek(3., true);
    session.audio().process(block);
    REQUIRE(block.getSample(0, 0) == 1.f);
    REQUIRE(fx.getParent() == owner);
    REQUIRE(controllerLabel(cc, false, owner).startsWith("Rosin"));
    REQUIRE(saveProject(session.project(), file.getFile(), {}).wasOk());
    REQUIRE(readProject(file.getFile(), project).wasOk());
    REQUIRE(controllerLabel(cc, false, find(project, "a")).startsWith("Rosin"));
}

TEST_CASE_METHOD(Fixture, "Audio inserts support parameter lanes without MIDI routing", "[daw][plugin-automation]") {
    Tree audio("track", { { "id", "audio" }, { "audio", true } });
    project.appendChild(audio, nullptr);
    auto fx = append(audio, "Trim");
    UndoManager undo;
    EditResult changes;
    auto create = object({ { "type", "createAutomationClip" }, { "trackId", "audio" }, { "slotId", fx["id"] },
            { "parameterId", "level" }, { "startBeat", 0. }, { "lengthBeats", 4. } });
    REQUIRE(edit(project, create, undo, catalog, changes).wasOk());
    auto clip = find(audio, changes.id);
    const int lane = laneOf(clip);
    REQUIRE(isParameterLane(lane));
    clip.setProperty("cc", Array<var> { controlEvent({ lane, 63, 0. }, 0.) }, nullptr);
    REQUIRE(SequenceNode::prepare(audio, 120., 48000.).empty());
    load();
    process(128);
    REQUIRE(std::abs(engine->plugin(fx["id"])->getParameters()[0]->getValue() - 63.f / 127.f) < 0.001f);
    auto more = object({ { "type", "createAutomationClip" }, { "trackId", "audio" },
            { "controller", lane }, { "startBeat", 4. }, { "lengthBeats", 4. } });
    REQUIRE(edit(project, more, undo, catalog, changes).wasOk());
    REQUIRE(validate(project).wasOk());
    find(audio, changes.id).setProperty("parameterId", "other", nullptr);
    REQUIRE(validate(project).failed());
}

TEST_CASE_METHOD(Fixture, "Deleting a track restores its position, clips and live plugin states on undo", "[daw][mix]") {
    Session session(catalog);
    auto source = track("seed", {});
    for (auto id : { "lead", "bass" }) {
        run(session, object({ { "type", "addTrack" }, { "trackId", id } }));
    }
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "lead" }, { "slotId", "synth" },
            { "plugin", source.getChildWithName("instrument")["plugin"] } }));
    waitForGraph(session);
    run(session, object({ { "type", "addEffect" }, { "trackId", "lead" }, { "slotId", "fx" },
            { "plugin", append(source, "Double")["plugin"] } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "lead" }, { "clipId", "notes" },
            { "startBeat", 0. }, { "lengthBeats", 4. }, { "notes", Array<var> { note(0., 1.) } } }));
    run(session, object({ { "type", "createAutomationClip" }, { "trackId", "lead" }, { "clipId", "mod" },
            { "controller", 1 }, { "startBeat", 0. }, { "lengthBeats", 4. } }));
    auto state = [&](String id) -> MemoryBlock& {
        auto* processor = dynamic_cast<Probe*>(session.audio().plugin(id));
        REQUIRE(processor);
        return processor->preset;
    };
    state("synth") = MemoryBlock("lead", 4);
    state("fx") = MemoryBlock("wet", 3);
    const auto root = session.project();
    const auto revision = session.revision();
    for (auto id : { "master", "unknown" }) {
        REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "deleteTrack" }, { "trackId", id } }))["ok"]);
    }
    REQUIRE(session.revision() == revision);
    REQUIRE(session.selection() == "mod");
    run(session, object({ { "type", "deleteTrack" }, { "trackId", "lead" } }));
    waitForGraph(session);
    REQUIRE(session.revision() == revision + 1);
    REQUIRE(session.selection().isEmpty());
    REQUIRE(root.getNumChildren() == 2);
    REQUIRE(root.getChild(1)["id"].toString() == "bass");
    REQUIRE_FALSE(session.audio().plugin("synth"));
    REQUIRE_FALSE(session.audio().plugin("fx"));

    run(session, object({ { "type", "undo" } }));
    waitForGraph(session);
    const auto restored = root.getChild(1);
    REQUIRE(restored["id"].toString() == "lead");
    REQUIRE(find(restored, "notes")["notes"].size() == 1);
    REQUIRE((int) find(restored, "mod")["controller"] == 1);
    REQUIRE(state("synth") == MemoryBlock("lead", 4));
    REQUIRE(state("fx") == MemoryBlock("wet", 3));
    run(session, object({ { "type", "redo" } }));
    waitForGraph(session);
    REQUIRE_FALSE(find(root, "lead").isValid());
    REQUIRE_FALSE(session.audio().plugin("synth"));
}

TEST_CASE_METHOD(Fixture, "The header meter follows either side of a hard-panned track", "[daw][ui][mix]") {
    Session session(catalog);
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "plugin", plugin } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 0. },
            { "lengthBeats", 4. }, { "notes", Array<var> { note(0., 2.) } } }));
    const double pan = GENERATE(-1., 1.);
    run(session, object({ { "type", "setPan" }, { "trackId", "a" }, { "pan", pan } }));
    Workspace view(session);
    view.setSize(980, 660);
    const auto meter = [&] { return view.createComponentSnapshot({ 0, 134, 335, 5 }); };
    const auto quiet = meter();
    session.audio().seek(0., true);
    AudioBuffer<float> block(2, 256);
    for (int i = 0; i < 20; ++i) {
        session.audio().process(block);
    }
    MessageManager::getInstance()->runDispatchLoopUntil(65);
    const auto playing = meter();
    REQUIRE(playing.getPixelAt(180, 0) != quiet.getPixelAt(180, 0));
    REQUIRE(playing.getPixelAt(180, 0) == playing.getPixelAt(1, 4));
    REQUIRE(playing.getPixelAt(180, 3) == quiet.getPixelAt(180, 3));
}

TEST_CASE_METHOD(Fixture, "Header tips explain icon actions and skip readable names and gain knobs", "[daw][ui][mix]") {
    Session session(catalog);
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" }, { "name", "Pulse" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "plugin", plugin } }));
    waitForGraph(session);
    Workspace view(session);
    TooltipWindow* tip = nullptr;
    for (auto* child : view.getChildren()) {
        if (auto* popup = dynamic_cast<TooltipWindow*>(child)) {
            tip = popup;
        }
    }
    REQUIRE(tip != nullptr);
    const auto hover = [&](Point<float> point) {
        const auto now = Time::getCurrentTime();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(), point, {}, 0.f, 0.f, 0.f, 0.f, 0.f,
                &view, &view, now, point, now, 0, false);
        view.mouseMove(event);
        REQUIRE(tip->isVisible() == view.getTooltip().isNotEmpty());
        if (tip->isVisible()) {
            REQUIRE(tip->getBottom() <= point.y);
        }
        return view.getTooltip();
    };
    REQUIRE(hover({ 45.f, 167.f }).isEmpty());
    REQUIRE(hover({ 238.f, 167.f }).contains("Automate"));
    REQUIRE(hover({ 105.f, 167.f }).isEmpty());
    REQUIRE(hover({ 55.f, 195.f }).isEmpty());
    REQUIRE_FALSE(tip->hitTest(tip->getWidth() / 2, tip->getHeight() / 2));
    REQUIRE(hover({ 307.f, 168.f }).isEmpty());
    REQUIRE(view.getMouseCursor() == MouseCursor::UpDownResizeCursor);
    REQUIRE(hover({ 307.f, 98.f }).isEmpty());
    REQUIRE(view.getMouseCursor() == MouseCursor::UpDownResizeCursor);
    REQUIRE(hover({ 214.f, 180.f }).isEmpty());
}

static bool editorVisible(const String& name) {
    auto& desktop = Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i) {
        if (auto* editor = dynamic_cast<EditorWindow*>(desktop.getComponent(i))) {
            if (editor->isVisible() && editor->getName() == name) {
                return true;
            }
        }
    }
    return false;
}

TEST_CASE_METHOD(Fixture, "Insert faces open editors and only their power buttons toggle bypass", "[daw][ui][mix]") {
    Session session(catalog);
    auto source = track("seed", {});
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    for (String id : { "a", "master" }) {
        const auto plugin = append(source, id == "a" ? "Delay" : "Double")["plugin"];
        run(session, object({ { "type", "addEffect" }, { "trackId", id },
                { "slotId", id + "-fx" }, { "plugin", plugin } }));
        waitForGraph(session);
    }
    Workspace view(session);
    view.setSize(1280, 872);
    const auto event = [&](float x, float y) {
        const Point<float> point(x, y);
        const auto now = Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &view, &view, now, point, now, 1, false);
    };
    auto check = [&](String id, float y) {
        auto slot = effectSlots(find(session.project(), id)).front();
        const String name = slot["name"];
        const auto body = event(84.f, y);
        const auto power = event(49.f, y);
        const int revision = session.revision();
        view.mouseDown(body);
        view.mouseUp(body);
        REQUIRE(editorVisible(name));
        REQUIRE_FALSE((bool) slot["bypass"]);
        REQUIRE(session.revision() == revision);
        run(session, object({ { "type", "closePluginEditor" }, { "slotId", slot["id"] } }));
        view.mouseMove(power);
        REQUIRE(view.getTooltip() == "Bypass " + name);
        view.mouseDown(power);
        view.mouseDrag(body);
        view.mouseUp(body);
        REQUIRE(session.revision() == revision);
        REQUIRE_FALSE(editorVisible(name));
        view.mouseDown(power);
        view.mouseUp(power);
        REQUIRE((bool) slot["bypass"]);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE_FALSE(editorVisible(name));
        view.mouseMove(power);
        REQUIRE(view.getTooltip() == "Enable " + name);
        view.mouseMove(body);
        REQUIRE(view.getTooltip().isEmpty());
        view.mouseDown(body);
        view.mouseUp(body);
        REQUIRE(editorVisible(name));
        REQUIRE((bool) slot["bypass"]);
        REQUIRE(session.revision() == revision + 1);
        run(session, object({ { "type", "closePluginEditor" }, { "slotId", slot["id"] } }));
        view.mouseDown(power);
        view.mouseUp(power);
        REQUIRE_FALSE((bool) slot["bypass"]);
        REQUIRE_FALSE(editorVisible(name));
        run(session, object({ { "type", "undo" } }));
        REQUIRE((bool) slot["bypass"]);
        run(session, object({ { "type", "undo" } }));
        REQUIRE_FALSE((bool) slot["bypass"]);
    };
    check("a", 195.f);
    for (auto* child : view.getChildren()) {
        if (auto* button = dynamic_cast<IconButton*>(child); button && button->getName() == "Expand mixer") {
            button->onClick();
            break;
        }
    }
    check("master", 117.f);
}

TEST_CASE_METHOD(Fixture, "Expanded mixer drops follow the audio row past automation and undo once", "[daw][ui][mix]") {
    Session session(catalog);
    auto source = track("seed", {});
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "createAutomationClip" }, { "trackId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 16 } }));
    run(session, object({ { "type", "addTrack" }, { "trackId", "b" } }));
    for (String name : { "Delay", "Double" }) {
        const auto plugin = append(source, name)["plugin"];
        run(session, object({ { "type", "addEffect" }, { "trackId", "b" },
                { "slotId", name }, { "plugin", plugin } }));
        waitForGraph(session);
    }
    Workspace view(session);
    view.setSize(1280, 872);
    for (auto* child : view.getChildren()) {
        if (auto* button = dynamic_cast<IconButton*>(child); button && button->getName() == "Expand mixer") {
            button->onClick();
            break;
        }
    }
    const auto event = [&](Point<float> point) {
        const auto now = Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &view, &view, now, point, now, 1, false);
    };
    const auto revision = session.revision();
    const auto down = event({ 85.f, 315.f });
    view.mouseMove(down);
    REQUIRE(view.getTooltip().isEmpty());
    view.mouseDown(down);
    REQUIRE(view.getTooltip().isEmpty());
    const auto outside = down.withNewPosition(Point<float> { 268.f, 233.f });
    view.mouseDrag(outside);
    view.mouseUp(outside);
    REQUIRE(session.revision() == revision);
    view.mouseDown(down);
    view.mouseDrag(outside);
    view.mouseDrag(down);
    view.mouseUp(down);
    REQUIRE(session.revision() == revision);
    REQUIRE_FALSE(editorVisible("Delay"));
    view.mouseDown(down);
    const auto drop = down.withNewPosition(Point<float> { 135.f, 315.f });
    view.mouseDrag(drop);
    REQUIRE(session.revision() == revision);
    view.mouseUp(drop);
    waitForGraph(session);
    REQUIRE(session.revision() == revision + 1);
    const auto lane = find(session.project(), "b");
    REQUIRE(effectSlots(lane).front()["id"].toString() == "Double");
    run(session, object({ { "type", "undo" } }));
    waitForGraph(session);
    REQUIRE(effectSlots(lane).front()["id"].toString() == "Delay");
}

TEST_CASE_METHOD(Fixture, "A frozen project owns nested events and captured processor bytes", "[daw][snapshot]") {
    auto event = note(0, 1);
    auto lane = track("lane", { event });
    auto synth = lane.getChildWithName("instrument");
    synth.setProperty("state", var("old", 3), nullptr);
    auto fx = append(lane, "Trim");
    fx.setProperty("state", var(MemoryBlock()), nullptr);
    const ProjectSnapshot snapshot(project, "lane-clip");

    event.getDynamicObject()->setProperty("pitch", 72);
    synth.setProperty("state", var("new", 3), nullptr);
    lane.removeChild(fx, nullptr);

    TemporaryFile file(".amr");
    REQUIRE(snapshot.write(file.getFile()).wasOk());
    Tree restored;
    REQUIRE(readProject(file.getFile(), restored).wasOk());
    REQUIRE(restored["selectedClip"].toString() == "lane-clip");
    REQUIRE((int) locate(restored, "lane-clip")["notes"][0]["pitch"] == 48);
    REQUIRE(locate(restored, synth["id"])["state"] == var("old", 3));
    REQUIRE(locate(restored, fx["id"])["state"] == var(MemoryBlock()));
}

TEST_CASE_METHOD(Fixture, "Archive references protect state while legacy projects remain readable", "[daw][snapshot]") {
    auto slot = track("lane", {}).getChildWithName("instrument");
    slot.setProperty("id", "s", nullptr);
    slot.setProperty("state", var("old", 3), nullptr);
    TemporaryFile source(".amr");
    REQUIRE(saveProject(project, source.getFile(), {}).wasOk());
    ZipFile archive(source.getFile());
    ZipFile::Builder builder;
    const auto now = Time::getCurrentTime();
    const auto legacy = GENERATE(false, true);
    const auto missing = GENERATE(false, true);
    if (legacy) {
        const auto json = JSON::toString(describe(project));
        builder.addEntry(new MemoryInputStream(json.toRawUTF8(), json.getNumBytesAsUTF8(), true),
                5, "manifest.json", now);
    } else {
        builder.addEntry(archive.createStreamForEntry(*archive.getEntry("manifest.json")), 5, "manifest.json", now);
    }
    if (!missing) {
        builder.addEntry(new MemoryInputStream("new", 3, true), 5, "states/73.bin", now);
    }
    TemporaryFile file(".amr");
    {
        FileOutputStream out(file.getFile());
        REQUIRE(builder.writeToStream(out, nullptr));
    }
    Tree restored = project;
    const auto result = readProject(file.getFile(), restored);
    if (legacy) {
        REQUIRE(result.wasOk());
        REQUIRE(locate(restored, "s")["state"] == (missing ? var() : var("new", 3)));
    } else {
        REQUIRE(result.failed());
        REQUIRE(restored == project);
        REQUIRE(slot["state"] == var("old", 3));
    }
}

TEST_CASE_METHOD(Fixture, "Resaving with a missing instrument preserves its opaque state", "[daw]") {
    auto slot = track("lane", {}).getChildWithName("instrument");
    const MemoryBlock bytes("\x01\0\xff", 3);
    slot.setProperty("plugin", "unavailable", nullptr);
    slot.setProperty("state", var(bytes), nullptr);
    TemporaryFile source(".amr");
    REQUIRE(saveProject(project, source.getFile(), {}).wasOk());

    Session session(catalog);
    run(session, object({ { "type", "openProject" }, { "path", source.getFile().getFullPathName() } }));
    REQUIRE_FALSE(session.busy());
    REQUIRE(session.audio().errors.size() == 1);
    REQUIRE(session.audio().errors[0].contains("unavailable"));

    TemporaryFile saved(".amr");
    run(session, object({ { "type", "saveProject" }, { "path", saved.getFile().getFullPathName() } }));
    Tree restored;
    REQUIRE(readProject(saved.getFile(), restored).wasOk());
    const auto state = locate(restored, slot["id"].toString())["state"];
    REQUIRE(state.isBinaryData());
    REQUIRE(*state.getBinaryData() == bytes);
}

TEST_CASE_METHOD(Fixture, "Batches roll back on overlap and undo partial edits together", "[daw]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "lane" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "lane" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(1., 0.25) } } }));
    auto snapshot = [&] { return JSON::toString(describe(session.project())); };
    const auto original = snapshot();
    const auto tempo = object({ { "type", "setTempo" }, { "tempo", 145 } });
    const auto overlap = object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "startBeat", 1 } });
    const auto invalid = object({ { "type", "batch" }, { "commands", Array<var> { tempo, overlap } } });
    REQUIRE_FALSE((bool) session.dispatch(invalid)["ok"]);
    REQUIRE(snapshot() == original);

    const auto edit = object({ { "type", "editNotes" }, { "clipId", "a" },
            { "edits", Array<var> { object({ { "index", 0 }, { "pitch", 73 } }) } } });
    run(session, object({ { "type", "batch" }, { "commands", Array<var> { tempo, edit } } }));
    const auto notes = locate(session.project(), "a")["notes"];
    REQUIRE((int) notes[0]["pitch"] == 73);
    REQUIRE((double) notes[0]["beat"] == 1.);
    REQUIRE((double) session.project()["tempo"] == 145.);
    run(session, object({ { "type", "undo" } }));
    REQUIRE(snapshot() == original);

    run(session, object({ { "type", "splitClip" }, { "clipId", "a" }, { "startBeat", 2 }, { "newId", "b" } }));
    run(session, object({ { "type", "undo" } }));
    REQUIRE(snapshot() == original);
    run(session, object({ { "type", "redo" } }));
    REQUIRE((double) locate(session.project(), "b")["offset"] == 2.);
}

TEST_CASE_METHOD(Fixture, "Global pitch follows held and auditioned notes without remapping Steps", "[daw][pitch]") {
    auto melody = track("keys", { note(0., 2.) });
    auto drums = track("drums", { note(0., 2.) });
    drums.setProperty("steps", true, nullptr);
    project.setProperty("pitchOffset", 7, nullptr);
    for (bool offline : { false, true }) {
        load(48000, 128, offline);
        auto* keys = dynamic_cast<Probe*>(engine->plugin(melody.getChildWithName("instrument")["id"]));
        auto* kit = dynamic_cast<Probe*>(engine->plugin(drums.getChildWithName("instrument")["id"]));
        REQUIRE(keys);
        REQUIRE(kit);
        REQUIRE(process(64).getSample(0, 0) == 2.f);
        REQUIRE(keys->lastNote == 55);
        REQUIRE(kit->lastNote == 48);
        keys->ignoreAllNotesOff = true;
        engine->previewPitch(-5);
        REQUIRE(process(64).getSample(0, 0) == 2.f);
        REQUIRE(keys->lastNote == 43);
        REQUIRE(kit->starts == 1);
        keys->ignoreAllNotesOff = false;
        engine->seek(2. - 32. / 24000., true);
        const auto release = process(64);
        REQUIRE(release.getSample(0, 31) == 2.f);
        REQUIRE(release.getSample(0, 32) == 0.f);
        engine->seek(0., false);
        engine->audition("keys", 2);
        REQUIRE(process(64).getMagnitude(0, 64) == 0.f);
        engine->audition("keys", 60);
        REQUIRE(process(64).getSample(0, 0) == 1.f);
        REQUIRE(keys->lastNote == 55);
        engine->audition("keys", -1);
        REQUIRE(process(64).getMagnitude(0, 64) == 0.f);
    }
}

TEST_CASE_METHOD(Fixture, "Pitch slider previews a drag and saves a single undoable offset", "[daw][ui][pitch]") {
    Session session(catalog);
    TemporaryFile recent(".txt"), file(".amr");
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "slotId", "synth" }, { "plugin", plugin } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "riff" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
    Workspace window(session, recent.getFile());
    window.setSize(980, 660);
    auto* slider = findControl<Slider>(window, "Global pitch");
    REQUIRE(slider);
    REQUIRE(slider->getY() < 44);
    for (auto* child : window.getChildren()) {
        if (child != slider && child->isVisible()) {
            REQUIRE_FALSE(slider->getBounds().intersects(child->getBounds()));
        }
    }
    auto& live = session.audio();
    auto* synth = dynamic_cast<Probe*>(live.plugin("synth"));
    REQUIRE(synth);
    live.seek(0., true);
    AudioBuffer<float> audio(2, 64);
    live.process(audio);
    const auto revision = session.revision();
    const auto channel = live.channelRevision("a");
    const auto master = live.channelRevision("master");
    const auto now = Time::getCurrentTime();
    Point<float> origin(slider->getPositionOfValue(0.), 14.f);
    MouseEvent down(Desktop::getInstance().getMainMouseSource(), origin, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, slider, slider, now, origin, now, 1, false);
    slider->mouseDown(down);
    for (int value : { 3, 7 }) {
        slider->mouseDrag(down.withNewPosition(Point<float>(slider->getPositionOfValue(value), 14.f)));
        live.process(audio);
        REQUIRE(synth->lastNote == 48 + value);
        REQUIRE(session.revision() == revision);
    }
    slider->mouseUp(down);
    REQUIRE(session.revision() == revision + 1);
    REQUIRE(live.channelRevision("a") > channel);
    REQUIRE(live.channelRevision("master") > master);
    REQUIRE((int) session.project()["pitchOffset"] == 7);
    REQUIRE((int) locate(session.project(), "riff")["notes"][0]["pitch"] == 48);
    run(session, object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    Tree saved;
    REQUIRE(readProject(file.getFile(), saved).wasOk());
    REQUIRE((int) saved["pitchOffset"] == 7);
    run(session, object({ { "type", "undo" } }));
    live.process(audio);
    REQUIRE(synth->lastNote == 48);
    run(session, object({ { "type", "redo" } }));
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(slider->getValue() == 7.);
    slider->mouseDoubleClick(down);
    REQUIRE((int) session.project()["pitchOffset"] == 0);
    for (double invalid : { 0.5, 13., -13. }) {
        REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setPitchOffset" }, { "pitchOffset", invalid } }))["ok"]);
    }
}

TEST_CASE_METHOD(Fixture, "Editing and history leave unrelated sustained voices alone", "[daw]") {
    Session session(catalog);
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    for (String id : { "a", "b" }) {
        run(session, object({ { "type", "addTrack" }, { "trackId", id } }));
        run(session, object({ { "type", "createClip" }, { "trackId", id }, { "clipId", id + "-notes" },
                { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
        run(session, object({ { "type", "loadInstrument" }, { "trackId", id }, { "slotId", id + "-step" },
                { "plugin", plugin } }));
        waitForGraph(session);
    }
    auto& engine = session.audio();
    auto* a = dynamic_cast<Probe*>(engine.plugin("a-step"));
    auto* b = dynamic_cast<Probe*>(engine.plugin("b-step"));
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    AudioBuffer<float> buffer(2, 128);
    engine.seek(1., true);
    engine.process(buffer);
    REQUIRE(a->starts == 1);
    REQUIRE(b->starts == 1);

    run(session, object({ { "type", "editNotes" }, { "clipId", "a-notes" },
            { "edits", Array<var> { object({ { "index", 0 }, { "beat", 2. } }) } } }));
    engine.process(buffer);
    REQUIRE(buffer.getSample(0, 0) == 1.f);
    run(session, object({ { "type", "undo" } }));
    engine.process(buffer);
    REQUIRE(buffer.getSample(0, 0) == 2.f);
    REQUIRE(a->starts == 2);
    run(session, object({ { "type", "redo" } }));
    engine.process(buffer);
    REQUIRE(buffer.getSample(0, 0) == 1.f);
    REQUIRE(b->starts == 1);
}

TEST_CASE_METHOD(Fixture, "Local validation rolls back bad content and mixer changes together", "[daw]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "notes" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
    const auto before = JSON::toString(describe(session.project()));
    for (const bool badGain : { true, false }) {
        auto gain = object({ { "type", "setTrackGain" }, { "trackId", "a" }, { "gain", badGain ? 13 : -3 } });
        auto notes = object({ { "type", "setNotes" }, { "clipId", "notes" },
                { "notes", Array<var> { note(0., badGain ? 1. : -1.) } } });
        auto reply = session.dispatch(object({ { "type", "batch" }, { "commands", Array<var> { gain, notes } } }));
        REQUIRE_FALSE((bool) reply["ok"]);
        REQUIRE(JSON::toString(describe(session.project())) == before);
    }
}

// Opt in on machines with a real audio output. The test instrument has no notes.
TEST_CASE_METHOD(Fixture, "Space during plugin loading starts the new graph or cancels on a second press",
        "[daw][.device]") {
    Session session(catalog);
    TemporaryFile recent(".txt");
    Workspace window(session, recent.getFile());
    REQUIRE(session.startDevice().isEmpty());
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "plugin", plugin } }));
    REQUIRE(session.busy());
    REQUIRE(window.keyPressed(KeyPress(KeyPress::spaceKey)));
    REQUIRE(session.playRequested());
    REQUIRE_FALSE(session.audio().playing.load());
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "addTrack" } }))["ok"]);
    SECTION("The queued request follows a seek and starts without a second press") {
        run(session, object({ { "type", "seek" }, { "beat", 4. } }));
        waitForGraph(session);
        REQUIRE(session.audio().playing.load());
        REQUIRE(session.audio().position.load() >= 4.);
    }
    SECTION("Space again cancels playback before publication") {
        REQUIRE(window.keyPressed(KeyPress(KeyPress::spaceKey)));
        waitForGraph(session);
        REQUIRE_FALSE(session.playRequested());
        REQUIRE_FALSE(session.audio().playing.load());
    }
}

TEST_CASE_METHOD(Fixture, "Device startup prepares the first buffer at the hardware rate without replacing plugins", "[daw]") {
    auto pluginId = track("seed", {}).getChildWithName("instrument")["plugin"];
    Session session(catalog);
    AudioSource& output = session;
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 0 },
            { "lengthBeats", 4 }, { "notes", Array<var> { note(1., 0.5) } } }));
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "slotId", "step" },
            { "plugin", pluginId } }));
    SECTION("First play after opening the project") {
        waitForGraph(session);
        auto* instrument = session.audio().plugin("step");
        REQUIRE(instrument != nullptr);
        session.audio().seek(0.99, true);
        output.prepareToPlay(512, 44100.);
        REQUIRE(session.audio().plugin("step") == instrument);
        REQUIRE(instrument->getSampleRate() == 44100.);
        AudioBuffer<float> buffer(2, 512);
        output.getNextAudioBlock({ &buffer, 0, 512 });
        REQUIRE(buffer.getSample(0, 219) == 0.f);
        REQUIRE(buffer.getSample(0, 220) == 1.f);
        MessageManager::getInstance()->runDispatchLoopUntil(25);
        REQUIRE(session.audio().plugin("step") == instrument);
        REQUIRE_FALSE(session.busy());
    }
    SECTION("Device change during asynchronous load and again off the message thread") {
        output.prepareToPlay(256, 44100.);
        waitForGraph(session);
        auto* instrument = session.audio().plugin("step");
        REQUIRE(instrument != nullptr);
        REQUIRE(instrument->getSampleRate() == 44100.);
        session.audio().seek(0.99, true);
        std::thread device([&] { output.prepareToPlay(512, 48000.); });
        device.join();
        AudioBuffer<float> buffer(2, 512);
        buffer.setSample(0, 0, 1.f);
        output.getNextAudioBlock({ &buffer, 0, 512 });
        REQUIRE(buffer.getMagnitude(0, 512) == 0.f);
        REQUIRE(session.audio().position.load() == 0.99);
        MessageManager::getInstance()->runDispatchLoopUntil(25);
        REQUIRE(instrument->getSampleRate() == 48000.);
        output.getNextAudioBlock({ &buffer, 0, 512 });
        REQUIRE(buffer.getSample(0, 239) == 0.f);
        REQUIRE(buffer.getSample(0, 240) == 1.f);
    }
}

TEST_CASE_METHOD(Fixture, "Scrolling back reveals playback recorded while the track was offscreen", "[daw][ui][spectrum]") {
    Session session(catalog);
    const auto plugin = track("seed", {}).getChildWithName("instrument")["plugin"];
    for (int i = 0; i < 6; ++i) {
        run(session, object({ { "type", "addTrack" }, { "trackId", "t" + String(i) },
                { "name", "Channel " + String(i) } }));
    }
    run(session, object({ { "type", "loadInstrument" }, { "trackId", "t0" }, { "plugin", plugin } }));
    waitForGraph(session);
    run(session, object({ { "type", "createClip" }, { "trackId", "t0" }, { "startBeat", 0 },
            { "lengthBeats", 4 }, { "notes", Array<var> { note(2., 0.125) } } }));
    Workspace window(session);
    window.setSize(1392, 640);
    const Point<float> button(265.f, 149.f);
    const auto now = Time::getCurrentTime();
    MouseEvent click(Desktop::getInstance().getMainMouseSource(), button, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, &window, &window, now, button, now, 1, false);
    auto select = [&](float y, bool reverse = false) {
        const Point<float> at(265.f, y);
        const auto mods = click.mods.withFlags(reverse ? ModifierKeys::shiftModifier : 0);
        MouseEvent event(click.source, at, mods, 1.f, 0.f, 0.f, 0.f, 0.f, &window, &window, now, at, now, 1, false);
        window.mouseDown(event);
        window.mouseUp(event);
    };
    select(149.f, true);
    const Rectangle<int> strip(342, 184, 42, 72);
    const auto before = window.createComponentSnapshot(strip);
    const auto master = [&] { return window.createComponentSnapshot({ 342, 74, 42, 59 }); };
    const auto silent = master();
    auto scroll = [&](float points) {
        MouseWheelDetails wheel {};
        wheel.deltaY = points / 512.f;
        wheel.isSmooth = true;
        window.mouseWheelMove(click, wheel);
        MessageManager::getInstance()->runDispatchLoopUntil(60);
    };
    scroll(-48.f);
    window.mouseMove(click.withNewPosition(Point<float>(141.f, 149.f)));
    REQUIRE(window.getMouseCursor() == MouseCursor::PointingHandCursor);

    // The note starts after more audio than the queue can hold without a consumer.
    session.audio().seek(0., true);
    AudioBuffer<float> block(2, 256);
    for (int i = 0; i < 224; ++i) {
        session.audio().process(block);
        if (i % 48 == 47) {
            MessageManager::getInstance()->runDispatchLoopUntil(60);
        }
    }
    session.audio().seek(0., false);
    scroll(48.f);
    const auto after = window.createComponentSnapshot(strip);
    auto changed = [&](int x) {
        for (int y = 0; y < strip.getHeight(); ++y) {
            if (before.getPixelAt(x, y) != after.getPixelAt(x, y)) {
                return true;
            }
        }
        return false;
    };
    REQUIRE_FALSE(changed(5));
    REQUIRE(changed(16));

    select(149.f, true);
    const auto trace = window.createComponentSnapshot(strip);
    select(149.f);
    const auto bands = window.createComponentSnapshot(strip);
    bool distinct = false;
    bool visible = false;
    for (int y = 0; y < strip.getHeight(); ++y) {
        visible |= trace.getPixelAt(16, y) != before.getPixelAt(16, y);
        distinct |= trace.getPixelAt(16, y) != after.getPixelAt(16, y);
        REQUIRE(bands.getPixelAt(16, y) == after.getPixelAt(16, y));
    }
    REQUIRE(visible);
    REQUIRE(distinct);

    const auto waveform = master();
    select(93.f);
    const auto spectrum = master();
    select(93.f, true);
    const auto restored = master();
    bool heard = false;
    bool different = false;
    for (int y = 0; y < waveform.getHeight(); ++y) {
        heard |= waveform.getPixelAt(16, y) != silent.getPixelAt(16, y);
        different |= waveform.getPixelAt(16, y) != spectrum.getPixelAt(16, y);
        REQUIRE(waveform.getPixelAt(16, y) == restored.getPixelAt(16, y));
    }
    REQUIRE(heard);
    REQUIRE(different);
    select(93.f, true);
    select(149.f);
    select(149.f, true);
    const auto cleared = window.createComponentSnapshot(strip);
    const auto off = master();
    for (int y = 0; y < off.getHeight(); ++y) {
        REQUIRE(off.getPixelAt(16, y) == silent.getPixelAt(16, y));
        REQUIRE(cleared.getPixelAt(16, y) == before.getPixelAt(16, y));
    }
}

TEST_CASE_METHOD(Fixture, "Timeline drag and agent move produce the same events and audio", "[daw][ui]") {
    auto lane = track("seed", {});
    auto pluginId = lane.getChildWithName("instrument")["plugin"];
    Session manual(catalog), scripted(catalog);
    run(manual, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(manual, object({ { "type", "loadInstrument" }, { "trackId", "a" }, { "plugin", pluginId } }));
    waitForGraph(manual);
    run(manual, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "phrase" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0, 0.25) } } }));
    TemporaryFile shared(".amr");
    REQUIRE(saveProject(manual.project(), shared.getFile(), "phrase").wasOk());
    run(scripted, object({ { "type", "openProject" }, { "path", shared.getFile().getFullPathName() } }));
    waitForGraph(scripted);
    Workspace window(manual);
    window.setSize(1336, 780);
    const Point<float> start(358, 170);
    const auto now = Time::getCurrentTime();
    MouseEvent down(Desktop::getInstance().getMainMouseSource(), start, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, &window, &window, now, start, now, 1, false);
    window.mouseDown(down);
    auto dragged = down.withNewPosition(start.translated(41, 0));
    const int revision = manual.revision();
    window.mouseDrag(dragged);
    REQUIRE(manual.revision() == revision);
    window.mouseUp(dragged);
    REQUIRE(manual.revision() == revision + 1);
    run(scripted, object({ { "type", "moveClip" }, { "clipId", "phrase" }, { "startBeat", 4.0 } }));
    const auto query = object({ { "type", "inspectClip" }, { "clipId", "phrase" } });
    REQUIRE(JSON::toString(run(manual, query)) == JSON::toString(run(scripted, query)));
    TemporaryFile first(".wav"), second(".wav");
    const auto bounce = [](Session& session, const File& path) {
        auto token = run(session, object({ { "type", "renderAudio" }, { "path", path.getFullPathName() },
                { "endBeat", 4.5 }, { "tailSeconds", 0 } }));
        var result;
        for (int i = 0; i < 100; ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
            result = run(session, object({ { "type", "getRenderStatus" }, { "jobId", token["jobId"] } }));
            if (result["status"].toString() != "running") {
                break;
            }
        }
        REQUIRE(result["status"].toString() == "done");
        REQUIRE((double) result["report"]["peak"] == 1.);
    };
    bounce(manual, first.getFile());
    bounce(scripted, second.getFile());
    REQUIRE(first.getFile().hasIdenticalContentTo(second.getFile()));
    run(manual, object({ { "type", "undo" } }));
    REQUIRE((double) run(manual, query)["startBeat"] == 0.);
}

TEST_CASE_METHOD(Fixture, "Humanize draws independently per pitch and source step and survives linked edits", "[daw][steps]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    Array<var> hits;
    for (int pitch : { 36, 38, 42 }) {
        for (int step = 1; step < 16; ++step) {
            hits.add(object({ { "pitch", pitch }, { "beat", step * .25 }, { "duration", .0625 } }));
        }
    }
    run(session, object({ { "type", "createClip" }, { "trackId", "kit" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", hits } }));
    run(session, object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    SequenceNode::ClipCache cache;
    auto times = [&](Tree root) {
        std::map<int, std::vector<int64>> result;
        for (const auto& event : SequenceNode::prepare(find(root, "kit"), 120., 48000., &cache)) {
            if (event.message.isNoteOn()) {
                result[event.message.getNoteNumber()].push_back(event.at);
            }
        }
        return result;
    };
    const auto straight = times(session.project());
    run(session, object({ { "type", "setHumanize" }, { "clipId", "a" }, { "humanize", 9 } }));
    const auto varied = times(session.project());
    REQUIRE(varied.at(36) != varied.at(38));
    REQUIRE(varied.at(38) != varied.at(42));
    for (int i = 0; i < 15; ++i) {
        REQUIRE(std::abs(varied.at(36)[i] - straight.at(36)[i]) <= 1296);
        REQUIRE(varied.at(36)[i + 15] == varied.at(36)[i] + 96000);
    }
    hits.remove(0);
    run(session, object({ { "type", "setNotes" }, { "clipId", "a" }, { "notes", hits } }));
    REQUIRE(times(session.project()).at(42) == varied.at(42));
    run(session, object({ { "type", "setHumanize" }, { "clipId", "b" }, { "timingSeed", 924 } }));
    const auto rerolled = times(session.project());
    REQUIRE(rerolled.at(42) != varied.at(42));
    TemporaryFile file(".amr");
    REQUIRE(saveProject(session.project(), file.getFile(), "b").wasOk());
    Tree restored;
    REQUIRE(readProject(file.getFile(), restored).wasOk());
    REQUIRE(times(restored) == rerolled);
    run(session, object({ { "type", "undo" } }));
    REQUIRE(times(session.project()).at(42) == varied.at(42));
}

TEST_CASE_METHOD(Fixture, "Steps shares swing and schedules audible kit lanes through history and reload", "[daw][steps]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(session, object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    auto kick = object({ { "beat", 0.25 }, { "duration", .125 }, { "pitch", 36 }, { "velocity", 104 } });
    run(session, object({ { "type", "createClip" }, { "trackId", "kit" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { kick } } }));
    run(session, object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    const auto track = find(session.project(), "kit");
    SequenceNode::ClipCache cache;
    auto schedule = [&] { return SequenceNode::prepare(track, 120., 48000., &cache); };
    REQUIRE(schedule().front().at == 6000);
    run(session, object({ { "type", "setSwing" }, { "clipId", "b" }, { "swing", 60 } }));
    REQUIRE(schedule().front().at == 7200);
    REQUIRE(schedule().at(2).at == 103200);
    REQUIRE((double) find(track, "a")["notes"][0]["beat"] == .25);
    run(session, object({ { "type", "setKitMix" }, { "trackId", "kit" }, { "kitSolo", 2 } }));
    REQUIRE(schedule().empty());
    run(session, object({ { "type", "undo" } }));
    REQUIRE(schedule().size() == 4);
    TemporaryFile file(".amr");
    REQUIRE(saveProject(session.project(), file.getFile(), "a").wasOk());
    Tree restored;
    REQUIRE(readProject(file.getFile(), restored).wasOk());
    REQUIRE((bool) find(restored, "kit")["steps"]);
    auto engine = std::make_shared<Engine>(48000., 512, true);
    engine->load(restored, catalog, [] {});
    engine->seek(0., true);
    AudioBuffer<float> buffer(2, 512);
    for (int i = 0; i < 14; ++i) {
        engine->process(buffer);
        REQUIRE(buffer.getMagnitude(0, 512) == 0.f);
    }
    engine->process(buffer);
    REQUIRE(buffer.getMagnitude(0, 32) == 0.f);
    REQUIRE(buffer.getMagnitude(32, 480) > .1f);
    run(session, object({ { "type", "resizeClip" }, { "clipId", "a" }, { "lengthBeats", .28 } }));
    REQUIRE(schedule().size() == 2);
    REQUIRE(schedule().front().at == 103200);
}

TEST_CASE_METHOD(Fixture, "Reordered coincident notes keep their own hidden spans and identities", "[daw][identity]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "lane" } }));
    const auto input = Array<var> { note(0., 4.), note(.5, 3.), note(6., .5) };
    run(session, object({ { "type", "createClip" }, { "trackId", "lane" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 2 }, { "offset", 1 }, { "notes", input } }));
    const auto clip = locate(session.project(), "a");
    const auto original = clip["notes"];
    REQUIRE_FALSE(input[0].hasProperty("eventId"));
    auto visible = phrase(clip, 120.);
    REQUIRE(visible.notes.size() == 2);
    REQUIRE(visible.notes[0].eventId.isNotEmpty());
    REQUIRE(visible.notes[0].eventId != visible.notes[1].eventId);
    std::swap(visible.notes[0], visible.notes[1]);
    visible.notes[0].velocity = 88;
    run(session, object({ { "type", "setNotes" }, { "clipId", "a" }, { "visibleOnly", true },
            { "notes", events(visible)["notes"] } }));
    const auto result = clip["notes"];
    REQUIRE(result[0]["eventId"] == original[2]["eventId"]);
    REQUIRE(result[1]["eventId"] == original[1]["eventId"]);
    REQUIRE((double) result[1]["beat"] == .5);
    REQUIRE((double) result[1]["duration"] == 3.);
    REQUIRE((int) result[1]["velocity"] == 88);
    REQUIRE(result[2]["eventId"] == original[0]["eventId"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setNotes" }, { "clipId", "a" },
            { "notes", Array<var> { result[1], result[1] } } }))["ok"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "editNotes" }, { "clipId", "a" },
            { "edits", Array<var> { object({ { "index", 0 }, { "eventId", "replacement" } }) } } }))["ok"]);
    REQUIRE(clip["notes"] == result);
    run(session, object({ { "type", "undo" } }));
    REQUIRE(clip["notes"] == original);
}

TEST_CASE_METHOD(Fixture, "Legacy linked patterns migrate once and survive resaving", "[daw][identity]") {
    project.removeProperty("projectId", nullptr);
    auto lane = track("lane", { note(0., 1.) });
    auto first = lane.getChildWithName("clip");
    first.setProperty("patternId", "shared", nullptr);
    auto second = first.createCopy();
    second.setProperty("id", "repeat", nullptr);
    second.setProperty("startBeat", 4., nullptr);
    lane.appendChild(second, nullptr);
    TemporaryFile file(".amr");
    REQUIRE(saveProject(project, file.getFile(), {}).wasOk());
    Tree loaded;
    REQUIRE(readProject(file.getFile(), loaded).wasOk());
    const auto lineage = loaded["projectId"];
    const auto notes = locate(loaded, "repeat")["notes"];
    REQUIRE(lineage.toString().isNotEmpty());
    REQUIRE(notes[0]["eventId"].toString().isNotEmpty());
    REQUIRE(notes.getArray() == locate(loaded, first["id"])["notes"].getArray());
    REQUIRE(saveProject(loaded, file.getFile(), {}).wasOk());
    REQUIRE(readProject(file.getFile(), loaded).wasOk());
    REQUIRE(loaded["projectId"] == lineage);
    REQUIRE(locate(loaded, "repeat")["notes"][0]["eventId"] == notes[0]["eventId"]);
}

TEST_CASE_METHOD(Fixture, "Linked note placements leave automation independent through trim, history and reload", "[daw]") {
    Session session(catalog);
    auto clip = [&](const String& id) { return locate(session.project(), id); };
    auto point = object({ { "beat", 1. }, { "controller", 1 }, { "value", 40 } });
    run(session, object({ { "type", "addTrack" }, { "trackId", "lane" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "lane" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 0.25), note(1., 0.25) } },
            { "cc", Array<var> { point } } }));
    auto duplicate = object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } });
    auto overlap = duplicate.clone();
    overlap.getDynamicObject()->setProperty("startBeat", 2.);
    REQUIRE_FALSE((bool) session.dispatch(overlap)["ok"]);
    REQUIRE_FALSE(clip("a").hasProperty("patternId"));
    run(session, duplicate);
    const auto pattern = clip("a")["patternId"];
    REQUIRE(pattern.toString().isNotEmpty());
    REQUIRE(clip("b")["patternId"] == pattern);
    run(session, object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "c" } }));
    REQUIRE((double) clip("c")["startBeat"] == 8.);
    run(session, object({ { "type", "resizeClip" }, { "clipId", "b" },
            { "offset", 1. }, { "lengthBeats", 3. } }));
    auto visible = phrase(clip("b"), 120.);
    REQUIRE(visible.notes.size() == 1);
    visible.notes.front().pitch = 55;
    run(session, object({ { "type", "setNotes" }, { "clipId", "b" }, { "visibleOnly", true },
            { "notes", events(visible)["notes"] } }));
    REQUIRE(phrase(clip("a"), 120.).notes.size() == 2);
    REQUIRE(phrase(clip("c"), 120.).notes.back().pitch == 55);
    run(session, object({ { "type", "undo" } }));
    REQUIRE(phrase(clip("c"), 120.).notes.back().pitch == 48);
    run(session, object({ { "type", "redo" } }));
    int occurrences = 0;
    for (const auto& event : SequenceNode::prepare(clip("a").getParent(), 120., 48000.)) {
        if (event.message.isNoteOn() && event.message.getNoteNumber() == 55) {
            ++occurrences;
        }
    }
    REQUIRE(occurrences == 3);
    REQUIRE_FALSE(clip("a").hasProperty("cc"));
    REQUIRE_FALSE(clip("b").hasProperty("cc"));
    const auto lane = find(session.project(), "lane");
    REQUIRE(lane.getNumChildren() == 4);
    const auto mod = lane.getChildWithProperty("controller", 1)["id"].toString();
    auto cc = object({ { "type", "editCCPoints" }, { "clipId", mod },
            { "edits", Array<var> { object({ { "index", 0 }, { "value", 88 } }) } } });
    const auto pointId = clip(mod)["cc"][0]["eventId"];
    REQUIRE(pointId.toString().isNotEmpty());
    run(session, cc);
    REQUIRE(events(phrase(clip(mod), 120.))["cc"][0]["eventId"] == pointId);
    REQUIRE(phrase(clip(mod), 120.).controls.front().value == 88);
    const auto malformed = object({ { "x", 0.2 }, { "y", 1.1 }, { "sharpness", 0.12 } });
    const auto badEdit = object({ { "index", 0 }, { "bend", malformed } });
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "editCCPoints" }, { "clipId", mod },
            { "edits", Array<var> { badEdit } } }))["ok"]);
    REQUIRE(phrase(clip(mod), 120.).controls.front().bend.straight());
    REQUIRE(phrase(clip("b"), 120.).controls.empty());
    run(session, object({ { "type", "makeClipUnique" }, { "clipId", "a" } }));
    REQUIRE_FALSE(clip("a").hasProperty("patternId"));
    REQUIRE(clip("c")["patternId"] == pattern);
    run(session, object({ { "type", "undo" } }));
    REQUIRE(clip("a")["patternId"] == pattern);
    run(session, object({ { "type", "redo" } }));
    TemporaryFile projectFile(".amaranthdaw");
    const auto path = projectFile.getFile().getFullPathName();
    run(session, object({ { "type", "saveProject" }, { "path", path } }));
    run(session, object({ { "type", "openProject" }, { "path", path } }));
    waitForGraph(session);
    REQUIRE(clip("b")["patternId"] == pattern);
    REQUIRE_FALSE(clip("a").hasProperty("patternId"));
    run(session, object({ { "type", "editNotes" }, { "clipId", "c" },
            { "edits", Array<var> { object({ { "index", 1 }, { "pitch", 60 } }) } } }));
    REQUIRE(phrase(clip("b"), 120.).notes.front().pitch == 60);
    REQUIRE(phrase(clip("a"), 120.).notes.back().pitch == 55);
    REQUIRE(phrase(clip("b"), 120.).notes.front().eventId == visible.notes.front().eventId);
    REQUIRE(clip(mod)["cc"][0]["eventId"] == pointId);
    REQUIRE(phrase(clip(mod), 120.).controls.front().value == 88);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setCCLane" }, { "clipId", "b" },
            { "cc", Array<var>() } }))["ok"]);
    run(session, object({ { "type", "deleteClip" }, { "clipId", "b" } }));
    REQUIRE_FALSE(clip("c").hasProperty("patternId"));
    run(session, object({ { "type", "undo" } }));
    REQUIRE(clip("c")["patternId"] == pattern);
}

TEST_CASE_METHOD(Fixture, "Editing velocity inside a trim preserves both hidden ends", "[daw]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "lane" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "lane" }, { "clipId", "clip" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { note(0., 4.) } } }));
    run(session, object({ { "type", "resizeClip" }, { "clipId", "clip" }, { "startBeat", 1 },
            { "lengthBeats", 2 }, { "offset", 1 } }));
    auto clip = locate(session.project(), "clip");
    auto visible = phrase(clip, 137.);
    REQUIRE(visible.notes.size() == 1);
    visible.notes.front().velocity = 66;
    run(session, object({ { "type", "setNotes" }, { "clipId", "clip" }, { "visibleOnly", true },
            { "notes", events(visible)["notes"] } }));
    run(session, object({ { "type", "resizeClip" }, { "clipId", "clip" }, { "startBeat", 0 },
            { "lengthBeats", 4 }, { "offset", 0 } }));
    auto restored = phrase(clip, 120.);
    REQUIRE(restored.notes.size() == 1);
    REQUIRE(restored.notes.front().durationSeconds == 2.);
    REQUIRE(restored.notes.front().velocity == 66);
}

TEST_CASE_METHOD(Fixture, "Controller clips have separate overlap, linking, trims and playback", "[daw]") {
    Session session(catalog);
    run(session, object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(session, object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "notes" },
            { "startBeat", 0. }, { "lengthBeats", 12. }, { "notes", Array<var> { note(2., 1.) } } }));
    auto point = [](int beat, int value) { return object({ { "beat", beat }, { "controller", 1 }, { "value", value } }); };
    run(session, object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "mod" },
            { "startBeat", 2. }, { "lengthBeats", 4. }, { "offset", 2. }, { "controller", 1 },
            { "cc", Array<var> { point(0, 0), point(8, 120) } } }));
    auto other = object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "other" },
            { "startBeat", 2. }, { "lengthBeats", 2. } });
    REQUIRE_FALSE((bool) session.dispatch(other)["ok"]);
    other.getDynamicObject()->setProperty("controller", 11);
    run(session, other);
    const auto lane = find(session.project(), "a");
    SequenceNode::ClipCache cache;
    auto prepare = [&](double tempo = 120.) {
        auto events = SequenceNode::prepare(lane, tempo, 48000., &cache);
        const auto cold = SequenceNode::prepare(lane, tempo, 48000.);
        REQUIRE(events.size() == cold.size());
        for (size_t i = 0; i < events.size(); ++i) {
            REQUIRE(events[i].at == cold[i].at);
            const auto& a = events[i].message;
            const auto& b = cold[i].message;
            REQUIRE(a.getRawDataSize() == b.getRawDataSize());
            REQUIRE(std::equal(a.getRawData(), a.getRawData() + a.getRawDataSize(), b.getRawData()));
        }
        return events;
    };
    auto scheduled = prepare();
    REQUIRE(scheduled.front().at == 48000);
    REQUIRE(scheduled.front().message.isControllerOfType(1));
    REQUIRE(scheduled.front().message.getControllerValue() == 30);
    REQUIRE(scheduled[1].message.isNoteOn());
    REQUIRE(prepare(60.).front().at == 96000);
    REQUIRE(scheduled.back().message.getControllerValue() == 90);
    run(session, object({ { "type", "duplicateClip" }, { "clipId", "mod" }, { "newId", "copy" } }));
    REQUIRE((double) find(lane, "copy")["startBeat"] == 6.);
    run(session, object({ { "type", "setCCLane" }, { "clipId", "copy" }, { "cc", Array<var> { point(2, 56) } } }));
    REQUIRE((int) find(lane, "mod")["cc"][0]["value"] == 56);
    run(session, object({ { "type", "makeClipUnique" }, { "clipId", "copy" } }));
    run(session, object({ { "type", "setCCLane" }, { "clipId", "copy" }, { "cc", Array<var>() } }));
    REQUIRE((int) find(lane, "mod")["cc"][0]["value"] == 56);
    run(session, object({ { "type", "deleteClip" }, { "clipId", "notes" } }));
    REQUIRE(prepare().front().message.isControllerOfType(1));
    run(session, object({ { "type", "moveClip" }, { "clipId", "mod" }, { "startBeat", 1. } }));
    REQUIRE(prepare().front().at == 24000);
    run(session, object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "intro" },
            { "startBeat", 0. }, { "lengthBeats", 1. }, { "cc", Array<var> { point(0, 0), point(1, 100) } } }));
    scheduled = prepare();
    REQUIRE(scheduled.back().at == 24000);
    REQUIRE(scheduled.back().message.getControllerValue() == 56);
}

TEST_CASE_METHOD(Fixture, "Opening embedded CC data creates independent automation for each controller", "[daw]") {
    auto lane = track("legacy", { note(1., 0.5) });
    auto first = object({ { "controller", 1 }, { "value", 60 }, { "beat", 1. } });
    auto second = object({ { "controller", 11 }, { "value", 85 }, { "beat", 2. } });
    find(lane, "legacy-clip").setProperty("cc", Array<var> { first, second }, nullptr);
    TemporaryFile file(".amr");
    REQUIRE(saveProject(project, file.getFile(), "legacy-clip").wasOk());
    Tree restored;
    REQUIRE(readProject(file.getFile(), restored).wasOk());
    const auto migrated = find(restored, "legacy");
    REQUIRE_FALSE(find(migrated, "legacy-clip").hasProperty("cc"));
    REQUIRE((int) migrated.getChildWithProperty("controller", 1)["cc"][0]["value"] == 60);
    REQUIRE((int) migrated.getChildWithProperty("controller", 11)["cc"][0]["value"] == 85);
    REQUIRE(saveProject(restored, file.getFile(), "legacy-clip").wasOk());
    Tree again;
    REQUIRE(readProject(file.getFile(), again).wasOk());
    REQUIRE(find(again, "legacy").getNumChildren() == 4);
}

TEST_CASE("Touch reduction bounds vertical CC error even with jitter and an abrupt turn", "[daw]") {
    AutomationTake take;
    AutomationTake::Points input;
    for (int i = 0; i <= 2000; ++i) {
        const double time = i * 0.007 + (i % 4) * 0.0003;
        const int value = roundToInt(i < 1000 ? 8. * time : 8. * (14. - time));
        input.push_back({ 1, value, time });
        take.sample(input.back());
    }
    REQUIRE(take.points().size() < 50);
    REQUIRE(take.points().front().timeSeconds == input.front().timeSeconds);
    REQUIRE(take.points().back().timeSeconds == input.back().timeSeconds);
    for (const auto& point : input) {
        REQUIRE(std::abs(AutomationTake::valueAt(take.points(), point.timeSeconds) - point.value) <= 1);
    }
}

TEST_CASE("Bends reflect across the diagonal and playback follows the drawn conic", "[daw]") {
    using Amaranth::ControlBend;
    const ControlBend centre;
    const auto projected = centre.moved({ 1., 0.25 });
    REQUIRE(projected.elbow == Point<double>(1., 0.5));
    for (double sharpness : { 0., 0.12, 1. }) {
        for (double x : { 0., 0.1, 0.6, 1. }) {
            for (double y : { 0., 0.3, 0.8, 1. }) {
                const ControlBend bend({ x, y }, sharpness);
                const ControlBend reflected({ y, x }, sharpness);
                double previous = 0.;
                for (int i = 0; i <= 64; ++i) {
                    const auto p = bend.at(i / 64.);
                    REQUIRE(p.y >= previous);
                    REQUIRE(std::abs(bend.value(p.x) - p.y) < 1.e-8);
                    REQUIRE(std::abs(reflected.value(p.y) - p.x) < 1.e-8);
                    previous = p.y;
                }
            }
        }
    }
}

TEST_CASE("Touch preserves trimmed points and curve shape outside the punch", "[daw]") {
    for (const bool shaped : { false, true }) {
        CAPTURE(shaped);
        AutomationTake::Points original { { 7, 12, -1. }, { 7, 103, 2. }, { 7, 0, 5. } };
        if (shaped) {
            original[0].bend = Amaranth::ControlBend({ 0.7, 0.1 }, 0.5);
            original[1].bend = Amaranth::ControlBend({ 0.15, 0.95 }, 0.75);
        }
        AutomationTake take;
        take.sample({ 7, 90, 1. });
        take.sample({ 7, 20, 3. });
        const auto result = take.splice(original, 4.);
        REQUIRE(result.size() == 6);
        REQUIRE(result.front().timeSeconds == -1.);
        REQUIRE(result.back().timeSeconds == 5.);
        REQUIRE(readBend(writeBend(result.front().bend)) == result.front().bend);
        REQUIRE(AutomationTake::valueAt(result, 2.) == 55);
        for (double t : { -0.9, -0.25, 0., 0.7, 0.99, 3.01, 3.5, 3.7, 4.1, 4.9 }) {
            REQUIRE(std::abs(AutomationTake::valueAt(original, t) - AutomationTake::valueAt(result, t)) <= 1);
        }
    }
}

TEST_CASE("Dense automation chases up to but excluding the seek sample", "[daw]") {
    std::vector<SequenceNode::Event> events;
    events.push_back({ 0, MidiMessage::noteOn(1, 54, (uint8) 91) });
    for (int i = 1; i < 100000; ++i) {
        events.push_back({ i, MidiMessage::controllerEvent(1, 1, i % 128) });
    }
    events.push_back({ 100000, MidiMessage::noteOff(1, 54) });
    const SequenceNode::Schedule schedule(std::move(events));
    size_t next = 0;
    for (int sample : { 99999, 256, 255, 257, 100000, 100001, 0 }) {
        const auto state = schedule.before(sample, next);
        REQUIRE(next == (size_t) sample);
        REQUIRE(state.notes[54] == (sample == 0 || sample > 100000 ? 0 : 91));
        REQUIRE(state.controls[1] == (sample == 0 ? -1 : jmin(sample - 1, 99999) % 128));
    }
}

TEST_CASE("Sustained expression notes receive pedal up after their note-off", "[daw][expression]") {
    Timeline clock { 0, 10, true, false };
    SequenceNode node(clock, 1);
    SequenceNode::Schedule schedule({
        { 0, MidiMessage::controllerEvent(1, 64, 127) },
        { 1, MidiMessage::noteOn(2, 56, (uint8) 101), true },
        { 5, MidiMessage::noteOff(2, 56), true },
        { 14, MidiMessage::controllerEvent(1, 64, 0) }
    });
    node.replace(schedule, false);
    AudioBuffer<float> block(2, 10);
    MidiBuffer midi;
    std::vector<int> pedal;
    for (clock.sample = 0; clock.sample < 20; clock.sample += 10) {
        node.processBlock(block, midi);
        for (const auto e : midi) {
            const auto m = e.getMessage();
            if (m.getChannel() == 2 && m.isControllerOfType(64)) {
                pedal.push_back(m.getControllerValue());
            }
        }
    }
    REQUIRE(pedal == std::vector<int> { 127, 0 });
}

TEST_CASE("Touch overrides one controller without interrupting notes or other controllers", "[daw]") {
    Timeline clock { 10, 10, true, false };
    SequenceNode node(clock, 3);
    auto prepare = [] {
        return SequenceNode::Schedule({
            { 0, MidiMessage::noteOn(3, 54, (uint8) 91) },
            { 2, MidiMessage::controllerEvent(3, 1, 7) },
            { 14, MidiMessage::controllerEvent(3, 1, 55) },
            { 17, MidiMessage::controllerEvent(3, 2, 23) }
        });
    };
    AudioBuffer<float> block(2, 10);
    MidiBuffer midi;
    auto schedule = prepare();
    node.replace(schedule, false);
    node.monitor(1, 88);
    node.processBlock(block, midi);
    int count = 0;
    for (auto event : midi) {
        const auto m = event.getMessage();
        if (m.isControllerOfType(1) || m.isControllerOfType(2)) {
            REQUIRE(m.getChannel() == 3);
            REQUIRE(m.getControllerValue() == (m.isControllerOfType(1) ? 88 : 23));
            ++count;
        }
    }
    REQUIRE(count == 2);
    clock.sample += 10;
    schedule = prepare();
    node.replace(schedule, true);
    node.monitor(1, -1);
    node.processBlock(block, midi);
    REQUIRE(midi.getNumEvents() == 2);
    REQUIRE((*midi.begin()).getMessage().isControllerOfType(1));
    REQUIRE((*midi.begin()).getMessage().getControllerValue() == 55);
    clock.sample += 10;
    node.processBlock(block, midi);
    REQUIRE(midi.isEmpty());
}

TEST_CASE("XY touch suppresses both lanes and restores playback without restarting notes", "[daw]") {
    Timeline clock { 10, 10, true, false };
    SequenceNode node(clock, 2);
    SequenceNode::Schedule schedule({
        { 0, MidiMessage::noteOn(2, 60, (uint8) 100) },
        { 1, MidiMessage::controllerEvent(2, 1, 42) },
        { 12, MidiMessage::controllerEvent(2, 1, 50) },
        { 15, MidiMessage::controllerEvent(2, 11, 90) },
        { 17, MidiMessage::controllerEvent(2, 74, 77) }
    });
    node.replace(schedule, false);
    AudioBuffer<float> block(2, 10);
    MidiBuffer midi;
    node.monitor(1, 26, 11, 72);
    node.processBlock(block, midi);
    SequenceNode::State state;
    for (auto e : midi) {
        state.apply(e.getMessage());
    }
    REQUIRE(state.controls[1] == 26);
    REQUIRE(state.controls[11] == 72);
    REQUIRE(state.controls[74] == 77);
    clock.sample = 20;
    node.monitor(1, -1);
    node.processBlock(block, midi);
    for (auto e : midi) {
        REQUIRE(e.getMessage().isController());
        state.apply(e.getMessage());
    }
    REQUIRE(state.controls[1] == 50);
    REQUIRE(state.controls[11] == 90);
}

}
