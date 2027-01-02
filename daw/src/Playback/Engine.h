#pragma once

#include <map>

#include "Hosting/Catalog.h"
#include "Hosting/PluginHosting.h"
#include "Playback/InstrumentGraph.h"
#include "Playback/Nodes.h"
#include "Playback/OutputClock.h"

namespace Daw {

class AudioClips;
class StudioKit;
class ChannelLink;

class Engine final :
        public juce::AudioPlayHead
    ,   public std::enable_shared_from_this<Engine> {
public:
    using Ready = std::function<void()>;

    Engine(double sampleRate, int blockSize, bool offline);
    ~Engine() override;

    void load(Tree root, Catalog& catalog, Ready ready);
    void prepareOutput(Tree root, double sampleRate, int blockSize);
    void refresh(Tree root, const ProjectChanges* changes = nullptr);
    bool refreshDetachedPreview(Tree root);
    void monitor(const juce::String& track, int controller, int value, int second = -1, int otherValue = -1);
    void capture(Tree root);
    juce::var loadedBuild(const juce::String& id) const;
    void rememberBuilds(Tree project) const;
    juce::String buildNotice() const;
    void captureTrack(Tree track);
    void captureSlot(Tree slot);
    void seek(double beat, bool start);
    void process(juce::AudioBuffer<float>& buffer, double presentationTime = 0., RenderPool* pool = nullptr);
    void setLowLatency(bool enabled);
    void refreshLatency();
    bool refreshParameterLabels();
    juce::String failedHelper() const;
    bool hasInstruments() const { return !instruments.empty(); }
    bool lowLatency() const { return monitoring; }
    int skippedEffects() const { return skipped; }
    void previewPitch(int semitones) { pitchOffset.store(semitones); }
    ChannelLink* connection(const juce::String& id) const;
    void previewMix(const juce::String& track, float gainDb, float pan);
    void audition(const juce::String& track, int pitch);
    std::optional<int> expressionChannel(Tree clip, const juce::String& eventId) const;
    juce::AudioPluginInstance* plugin(const juce::String& id) const;
    juce::uint64 channelRevision(const juce::String& id) const;
    void programChanged(const juce::String& slot);
    void monitorSpectrum(const juce::String& id, std::shared_ptr<Amaranth::StftInput> input);
    float peak(const juce::String& id, int channel) const;
    juce::Optional<PositionInfo> getPosition() const override;
    int latency() const { return graph.getLatencySamples(); }

    double sampleRate() const { return rate; }
    int blockSize() const { return block; }

    OutputClock outputClock;
    std::atomic<juce::uint64> transportPass { 0 };
    std::atomic<juce::uint64> restartPass { 0 };
    std::atomic<double> position { 0 };
    std::atomic<bool> playing { false };
    juce::StringArray errors;

private:
    using Graph = juce::AudioProcessorGraph;
    using Node = Graph::Node::Ptr;

    struct InstrumentSource {
        Node node;
        InstrumentGraph* graph = nullptr;
    };

    struct Chain {
        juce::String id;
        Graph* owner = nullptr;
        Node input, output, tap;
        int destination = 0;
        int tapChannel = 0;
        int firstChannel = 0;
        std::vector<Node> effects;
    };

    struct ParameterCurve {
        juce::AudioProcessorParameter* target;
        AutomationLane lane;
        double first = std::numeric_limits<double>::infinity();
        int touch = -1;
    };
    using ParameterKey = std::pair<juce::String, int>;
    std::map<ParameterKey, ParameterCurve> parameters;
    void scheduleParameter(Tree track, int controller);
    void applyParameters();

    struct Edge {
        Tree slot;
        Node node;
        ChannelLink* processor;
    };

    void rebuildRouting(bool prepare);
    void connectEdges();
    void indexTaps(Tree root);
    void refreshEdges(Tree root, bool solo, const ProjectChanges* changes);
    void route(Chain& chain);
    void removeListeners();
    void clearRouting();
    void placeInstruments(Tree root);
    Graph& graphFor(Tree slot);
    void loadNext();
    void attachPlugin(Tree slot, const juce::String& path, juce::var build,
            std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error);
    void connect(Tree root);
    void stereo(Node from, Node to, int firstChannel = 0, int destination = 0);
    void stereo(Graph& owner, Node from, Node to, int firstChannel, int destination = 0);
    Node inserts(Tree track, Node from);
    void processSegment(juce::AudioBuffer<float>& buffer, int offset, int count, RenderPool* pool);
    juce::int64 samples(double beats) const;

    double rate;
    int block;
    const bool offline;
    Timeline clock;
    std::atomic<int> pitchOffset { 0 };
    juce::SpinLock lock;
    double bpm = 120;
    juce::int64 loopStart = 0;
    juce::int64 loopEnd = 0;
    bool loop = false;
    juce::MidiBuffer midi;
    bool monitoring = false;
    int skipped = 0;
    std::atomic<bool> parameterInfoChanged { false };
    std::atomic<bool> latencyChanged { false };
    std::atomic<int> graphDelay { 0 };
    Graph graph;
    InstrumentBatch batch;
    std::map<juce::String, InstrumentSource> placement;
    std::vector<Chain> chains;
    std::map<juce::String, Edge> edges;
    std::set<juce::String> kitTaps, postTaps;
    std::map<juce::String, Node> slots;
    std::vector<std::pair<juce::String, IsolatedPlugin*>> helpers;
    std::map<juce::String, juce::String> instruments;
    std::map<juce::String, SequenceNode*> sources;
    std::map<juce::String, AudioClips*> audioSources;
    std::map<juce::String, StudioKit*> kits;
    std::map<juce::String, Level*> levels;
    std::multimap<juce::String, ChannelRevision*> pluginRevisions;
    std::vector<Tree> pending;
    Tree loadedProject;
    Tree loading;
    Catalog* catalog = nullptr;
    Ready onReady;
    PluginLoader loader;
};

}
