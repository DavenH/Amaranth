#pragma once

#include <map>

#include "Hosting/Catalog.h"
#include "Playback/Nodes.h"
#include "Playback/OutputClock.h"

namespace Daw {

class AudioClips;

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
    void monitor(const juce::String& track, int controller, int value, int second = -1, int otherValue = -1);
    void capture(Tree root);
    void seek(double beat, bool start);
    void process(juce::AudioBuffer<float>& buffer, double presentationTime = 0.);
    OutputClock outputClock;
    void previewMix(const juce::String& track, float gainDb, float pan);
    void audition(const juce::String& track, int pitch);
    juce::AudioPluginInstance* plugin(const juce::String& id) const;
    juce::uint64 channelRevision(const juce::String& id) const;
    void programChanged(const juce::String& slot);
    void monitorSpectrum(const juce::String& id, std::shared_ptr<Amaranth::StftInput> input);
    float peak(const juce::String& id, int channel) const;
    juce::Optional<PositionInfo> getPosition() const override;
    int latency() const { return graph.getLatencySamples(); }

    double sampleRate() const { return rate; }
    int blockSize() const { return block; }

    std::atomic<juce::uint64> transportPass { 0 };
    std::atomic<double> position { 0 };
    std::atomic<bool> playing { false };
    juce::StringArray errors;

private:
    using Graph = juce::AudioProcessorGraph;
    using Node = Graph::Node::Ptr;

    void loadNext();
    void connect(Tree root);
    void stereo(Node from, Node to);
    Node inserts(Tree track, Node from);
    void processSegment(juce::AudioBuffer<float>& buffer, int offset, int count);
    juce::int64 samples(double beats) const;

    double rate;
    int block;
    const bool offline;
    Timeline clock;
    juce::SpinLock lock;
    double bpm = 120;
    juce::int64 loopStart = 0;
    juce::int64 loopEnd = 0;
    bool loop = false;
    juce::MidiBuffer midi;
    Graph graph;
    std::map<juce::String, Node> slots;
    std::map<juce::String, SequenceNode*> sources;
    std::map<juce::String, AudioClips*> audioSources;
    std::map<juce::String, Level*> levels;
    std::map<juce::String, ChannelRevision*> pluginRevisions;
    std::vector<Tree> pending;
    Tree loading;
    Catalog* catalog = nullptr;
    Ready onReady;
};

}
