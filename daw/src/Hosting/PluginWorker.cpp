#include "Hosting/BridgeTransport.h"
#include "Hosting/EditorWindow.h"
#include "Hosting/FlStudioState.h"
#include "Hosting/PluginHosting.h"

#if JUCE_MAC
#include <unistd.h>

namespace Daw {

using namespace juce;
using namespace Bridge;

class Worker final :
        public PluginWorker
    ,   private Thread
    ,   private Timer
    ,   private AudioPlayHead {
public:
    explicit Worker(const File& directory) :
            Thread("Isolated plugin audio")
        ,   link(directory) {}

    ~Worker() override {
        stopTimer();
        if (plugin) {
            stopAudio();
            editor.reset();
            plugin->releaseResources();
            plugin->setPlayHead(nullptr);
        }
    }

    bool begin() {
        if (!link.open(false)) {
            return false;
        }
        link.shared->pid = getpid();
        startTimer(10);
        auto xml = parseXML(link.directory.getChildFile("plugin.xml"));
        PluginDescription type;
        if (!xml || !type.loadFromXml(*xml)) {
            fail("Invalid isolated plugin description");
            return true;
        }
        if (link.directory.getChildFile("Libs").isDirectory()
                && !link.directory.getChildFile("Libs").setAsCurrentWorkingDirectory()) {
            fail("Cannot enter FL Studio resource directory");
            return true;
        }
        formats.addDefaultFormats();
        formats.createPluginInstanceAsync(type, link.shared->rate, link.shared->block,
                [this](std::unique_ptr<AudioPluginInstance> instance, const String& error) {
                    if (!instance) {
                        fail(error);
                        return;
                    }
                    initialise(std::move(instance));
                });
        return true;
    }

private:
    void fail(const String& reason) {
        link.directory.getChildFile("error").replaceWithText(reason);
        link.shared->failed = true;
    }

    void initialise(std::unique_ptr<AudioPluginInstance> instance) {
        plugin = std::move(instance);
        auto& shared = *link.shared;
        plugin->setNonRealtime(shared.offline);
        MemoryBlock state;
        if (link.directory.getChildFile("state").loadFileAsData(state) && state.getSize()) {
            if (plugin->getPluginDescription().fileOrIdentifier == flIdentifier
                    && state.getSize() >= 22 && !memcmp(state.getData(), "FLhd", 4)) {
                if (!loadFlStudioVoice(*plugin, state)) {
                    fail("Cannot initialise the FL Studio AU program");
                    return;
                }
            } else {
                plugin->setStateInformation(state.getData(), (int) state.getSize());
            }
        }
        plugin->setPlayHead(this);
        plugin->enableAllBuses();
        shared.inputs = plugin->getTotalNumInputChannels();
        shared.channels = plugin->getTotalNumOutputChannels();
        const auto instrument = plugin->getPluginDescription().isInstrument;
        if ((instrument && (!plugin->acceptsMidi() || shared.inputs != 0)) || (!instrument && shared.inputs != 2)
                || shared.channels > maxChannels || shared.channels < 2 || shared.channels % 2) {
            fail("Unsupported isolated plugin layout");
            return;
        }
        midi.ensureSize(midiBytes);
        prepare();
        // FL loads its rack asynchronously after setStateInformation.
        readyAt = Time::getMillisecondCounterHiRes() + (link.directory.getChildFile("Libs").exists() ? 2000. : 0.);
    }

    void prepare() {
        auto& shared = *link.shared;
        plugin->setRateAndBufferSizeDetails(shared.rate, shared.block);
        plugin->prepareToPlay(shared.rate, shared.block);
        shared.latency = plugin->getLatencySamples();
        audio.setSize(shared.channels, maxFrames);
        if (!shared.offline && startRealtimeThread(RealtimeOptions().withApproximateAudioProcessingTime(shared.block, shared.rate))) {
            return;
        }
        if (!startThread(Priority::high)) {
            fail("Cannot start plugin audio thread");
        }
    }

    void stopAudio() {
        signalThreadShouldExit();
        link.signal();
        waitForThreadToExit(-1);
    }

    void timerCallback() override {
        auto& shared = *link.shared;
        if (shared.quit || getppid() == 1) {
            JUCEApplication::quit();
            return;
        }
        ++shared.heartbeat;
        if (!plugin || shared.failed) {
            return;
        }
        if (!shared.ready && readyAt > 0. && Time::getMillisecondCounterHiRes() >= readyAt) {
            shared.ready = true;
        }
        const auto command = shared.command.load();
        if (command != Command::idle) {
            handle(command);
            shared.command = Command::idle;
        }
    }

    void handle(Command command) {
        if (command == Command::capture) {
            MemoryBlock state;
            plugin->getStateInformation(state);
            if (!link.directory.getChildFile("state").replaceWithData(state.getData(), state.getSize())) {
                fail("Cannot capture isolated plugin state");
            }
        } else if (command == Command::prepare) {
            stopAudio();
            plugin->releaseResources();
            prepare();
        } else if (command == Command::show) {
            if (!editor) {
                editor = std::make_unique<EditorWindow>(*plugin);
            }
            editor->setVisible(true);
            editor->toFront(true);
            Process::makeForegroundProcess();
        } else if (command == Command::hide) {
            editor.reset();
        }
    }

    Optional<PositionInfo> getPosition() const override { return position; }

    void run() override {
        auto& shared = *link.shared;
        for (;;) {
            link.wait();
            if (threadShouldExit()) {
                return;
            }
            const auto next = shared.completed.load();
            if (next != shared.submitted.load()) {
                process(shared.packets[next % capacity]);
                shared.completed = next + 1;
            }
        }
    }

    void process(Packet& packet) {
        position = packet.position;
        if (packet.reset) {
            plugin->reset();
        }
        midi.clear();
        const uint8* bytes = packet.midi;
        midi.data.addArray(bytes, packet.bytes);
        audio.setSize(link.shared->channels, packet.frames, false, false, true);
        audio.clear();
        for (int ch = 0; ch < link.shared->inputs; ++ch) {
            audio.copyFrom(ch, 0, packet.audio[ch], packet.frames);
        }
        plugin->processBlock(audio, midi);
        for (int ch = 0; ch < audio.getNumChannels(); ++ch) {
            FloatVectorOperations::copy(packet.audio[ch], audio.getReadPointer(ch), packet.frames);
        }
    }

    Transport link;
    AudioPluginFormatManager formats;
    std::unique_ptr<AudioPluginInstance> plugin;
    std::unique_ptr<EditorWindow> editor;
    AudioBuffer<float> audio;
    MidiBuffer midi;
    PositionInfo position;
    double readyAt = 0.;
};

std::unique_ptr<PluginWorker> PluginWorker::start(const File& directory) {
    auto worker = std::make_unique<Worker>(directory);
    if (!worker->begin()) {
        return {};
    }
    return worker;
}

}
#endif
