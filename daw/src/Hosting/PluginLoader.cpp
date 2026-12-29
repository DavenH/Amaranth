#include "Hosting/BridgeTransport.h"
#include "Hosting/PluginHosting.h"

#if JUCE_MAC
#include <unistd.h>
#endif

namespace Daw {

using namespace juce;

#if JUCE_MAC
using namespace Bridge;

static bool prepareResources(const File& root, const File& application) {
    // FL looks up ../Resources/FL from Libs and again after changing to FL.
    const auto contents = application.getChildFile("Contents");
    const auto resources = root.getChildFile("Resources/FL");
    const auto repeat = root.getChildFile("Resources/Resources");
    const auto libs = root.getChildFile("Libs");
    const auto engine = contents.getChildFile("Libs/FLEngine_x64.dylib");
    if (libs.createDirectory().failed() || resources.createDirectory().failed() || repeat.createDirectory().failed()
            || !engine.createSymbolicLink(libs.getChildFile(engine.getFileName()), false)
            || !resources.createSymbolicLink(repeat.getChildFile("FL"), false)) {
        return false;
    }
    for (const auto& child : contents.getChildFile("Resources/FL").findChildFiles(File::findFilesAndDirectories, false)) {
        if (!child.createSymbolicLink(resources.getChildFile(child.getFileName()), false)) {
            return false;
        }
    }
    return true;
}

struct Connection {
    explicit Connection(const File& directory) :
            link(directory)
        ,   stream(link) {}

    ~Connection() {
        if (running && child.isRunning()) {
            link.shared->quit = true;
            if (!child.waitForProcessToFinish(300)) {
                child.kill();
                child.waitForProcessToFinish(500);
            }
        }
    }

    bool command(Command op) {
        auto& shared = *link.shared;
        if (shared.failed) {
            return false;
        }
        shared.command = op;
        const auto deadline = Time::getMillisecondCounterHiRes() + 1500.;
        while (shared.command != Command::idle && !shared.failed) {
            if (Time::getMillisecondCounterHiRes() >= deadline) {
                shared.failed = true;
                return false;
            }
            Thread::sleep(2);
        }
        return !shared.failed;
    }

    Transport link;
    Stream stream;
    ChildProcess child;
    MemoryBlock state;
    bool running = false;
};

struct LaunchRequest {
    PluginDescription type;
    HostingRule rule;
    std::unique_ptr<Connection> remote;
    double deadline = Time::getMillisecondCounterHiRes() + 30000.;

    String begin(const MemoryBlock* data, double rate, int block, bool offline) {
        if (block <= 0 || block > maxFrames) {
            return "Unsupported isolated plugin block size";
        }
        char path[] = "/tmp/strata-plugin-XXXXXXXXXXXX";
        if (!mkdtemp(path)) {
            return "Cannot create private plugin directory";
        }
        const File root(path);
        remote = std::make_unique<Connection>(root);
        if (!remote->link.open(true) || !type.createXml()->writeTo(root.getChildFile("plugin.xml"))) {
            return "Cannot prepare plugin transport";
        }
        if (rule.flApplication != File() && !prepareResources(root, rule.flApplication)) {
            return "Cannot prepare private FL Studio resources";
        }
        if (data && data->getSize() > 0) {
            remote->state = *data;
            if (!root.getChildFile("state").replaceWithData(data->getData(), data->getSize())) {
                return "Cannot prepare plugin state";
            }
        }
        auto& shared = *remote->link.shared;
        shared.rate = rate;
        shared.block = block;
        shared.offline = offline;
        auto executable = File::getSpecialLocation(File::currentExecutableFile);
        remote->running = remote->child.start(StringArray { executable.getFullPathName(),
                "--plugin-child", root.getFullPathName() }, 0);
        return remote->running ? String() : "Cannot start plugin helper";
    }

    bool finished() {
        auto& shared = *remote->link.shared;
        remote->running = remote->child.isRunning();
        return !remote->running || shared.ready || shared.failed || Time::getMillisecondCounterHiRes() >= deadline;
    }

    String error() const {
        const auto& shared = *remote->link.shared;
        if (remote->running && shared.ready && !shared.failed) {
            return {};
        }
        auto reason = remote->link.directory.getChildFile("error").loadFileAsString();
        return reason.isEmpty() ? "Plugin helper exited or timed out" : reason;
    }
};

class Proxy final :
        public AudioPluginInstance
    ,   public IsolatedPlugin
    ,   private Timer {
public:
    Proxy(const PluginDescription& type, HostingRule profile, std::unique_ptr<Connection> connection) :
            AudioPluginInstance(layout(type, connection->link.shared->channels))
        ,   description(type)
        ,   rule(std::move(profile))
        ,   remote(std::move(connection)) {
        startTimer(200);
    }

    static BusesProperties layout(const PluginDescription& type, int channels) {
        BusesProperties buses;
        if (!type.isInstrument) {
            buses.addBus(true, "In", AudioChannelSet::stereo(), true);
        }
        for (int ch = 0; ch < channels; ch += 2) {
            buses.addBus(false, "Output " + String(ch / 2 + 1), AudioChannelSet::stereo(), true);
        }
        return buses;
    }

    void prepareToPlay(double rate, int block) override {
        auto& shared = *remote->link.shared;
        if (rate != shared.rate || block != shared.block) {
            shared.rate = rate;
            shared.block = block;
            remote->command(Command::prepare);
            reset();
        }
        setLatencySamples(shared.latency + (shared.offline ? 0 : 2 * block));
    }

    void releaseResources() override {}
    void reset() override { remote->stream.reset(); }

    void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override {
        const SpinLock::ScopedTryLockType guard(swapLock);
        if (!guard.isLocked()) {
            audio.clear();
            midi.clear();
            return;
        }
        auto* head = getPlayHead();
        const auto position = head ? head->getPosition() : nullopt;
        remote->stream.process(audio, midi, position.orFallback(AudioPlayHead::PositionInfo()));
    }

    void getStateInformation(MemoryBlock& state) override {
        if (remote->command(Command::capture)) {
            MemoryBlock current;
            if (remote->link.directory.getChildFile("state").loadFileAsData(current)) {
                remote->state.swapWith(current);
            }
        }
        state = remote->state;
    }

    // State is supplied to the child before preparation. Reopening a document
    // creates a fresh proxy even when the saved slot IDs are identical.
    void setStateInformation(const void*, int) override {}
    void showEditor(bool open) override {
        if (open && failed() && !replacement) {
            auto request = std::make_unique<LaunchRequest>();
            request->type = description;
            request->rule = rule;
            auto error = request->begin(&remote->state, getSampleRate(), getBlockSize(), false);
            if (error.isNotEmpty()) {
                throw error;
            }
            replacement = std::move(request);
            startTimer(30);
        } else if (!failed()) {
            remote->command(open ? Command::show : Command::hide);
        }
    }

    bool failed() const override { return remote->link.shared->failed; }
    int processId() const override { return remote->link.shared->pid; }
    int underruns() const override { return remote->stream.misses; }
    void fillInPluginDescription(PluginDescription& type) const override { type = description; }
    const String getName() const override { return description.name; }
    bool acceptsMidi() const override { return description.isInstrument; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.; }
    AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 0; }
    int getCurrentProgram() override { return -1; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}

private:
    void finishRestart() {
        if (!replacement->finished()) {
            return;
        }
        auto request = std::move(replacement);
        auto& next = *request->remote->link.shared;
        if (request->error().isNotEmpty() || next.channels != getTotalNumOutputChannels()
                || next.rate != getSampleRate() || next.block != getBlockSize()) {
            stopTimer();
            return;
        }
        {
            const SpinLock::ScopedLockType guard(swapLock);
            remote.swap(request->remote);
        }
        stalls = 0;
        setLatencySamples(next.latency + 2 * next.block);
        startTimer(200);
        remote->command(Command::show);
    }

    void timerCallback() override {
        if (replacement) {
            finishRestart();
            return;
        }
        auto& shared = *remote->link.shared;
        if (!remote->child.isRunning()) {
            remote->running = false;
            shared.failed = true;
        }
        const auto beat = shared.heartbeat.load();
        const auto done = shared.completed.load();
        const bool stalled = beat == heartbeat || (shared.submitted != done && done == completed);
        stalls = stalled ? stalls + 1 : 0;
        heartbeat = beat;
        completed = done;
        if (stalls >= 15 && remote->running) {
            shared.failed = true;
            remote->child.kill();
            remote->running = !remote->child.waitForProcessToFinish(100);
        }
        if (shared.failed) {
            stopTimer();
        }
    }

    PluginDescription description;
    HostingRule rule;
    std::unique_ptr<Connection> remote;
    std::unique_ptr<LaunchRequest> replacement;
    SpinLock swapLock;
    unsigned heartbeat = 0;
    unsigned completed = 0;
    int stalls = 0;
};

struct PluginLoader::Launch : LaunchRequest {
    Completion finish;
};
#else
struct PluginLoader::Launch {};
#endif

PluginLoader::PluginLoader() = default;
PluginLoader::~PluginLoader() = default;

void PluginLoader::load(AudioPluginFormatManager& formats, const PluginDescription& type, ValueTree slot,
        double rate, int block, bool offline, Completion finish) {
  #if JUCE_MAC
    const auto rule = hostingRule(type, hostingSettingsFile());
    if (rule.error.isNotEmpty()) {
        finish(nullptr, rule.error);
        return;
    }
    if (rule.isolated) {
        auto launch = std::make_unique<Launch>();
        launch->type = type;
        launch->rule = rule;
        if (auto error = launch->begin(slot["state"].getBinaryData(), rate, block, offline); error.isNotEmpty()) {
            finish(nullptr, error);
            return;
        }
        launch->finish = std::move(finish);
        pending = std::move(launch);
        startTimer(20);
        return;
    }
  #else
    ignoreUnused(slot, offline);
  #endif
    formats.createPluginInstanceAsync(type, rate, block, std::move(finish));
}

void PluginLoader::timerCallback() {
  #if JUCE_MAC
    if (!pending->finished()) {
        return;
    }
    stopTimer();
    auto launch = std::move(pending);
    if (auto error = launch->error(); error.isNotEmpty()) {
        launch->finish(nullptr, error);
    } else {
        launch->finish(std::make_unique<Proxy>(launch->type, launch->rule, std::move(launch->remote)), {});
    }
  #endif
}

}
