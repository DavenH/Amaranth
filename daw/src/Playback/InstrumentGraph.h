#pragma once

#include <JuceHeader.h>

#include "Playback/RenderPool.h"

namespace Daw {

// A source in the mix graph. JUCE owns the MIDI and insert render plan
// inside this graph, including its temporary audio and MIDI buffers.
class InstrumentGraph final : public juce::AudioProcessorGraph {
public:
    void keepInstrument(NodeID id);
    void prepareToPlay(double rate, int block) override;
    using AudioProcessorGraph::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void render(int frames) noexcept;
    juce::int64 cost() const { return ticks; }

private:
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer events;
    bool rendered = false;
    juce::int64 ticks = 0;
};

class InstrumentBatch final : private RenderPool::Batch {
public:
    void clear() { jobs.clear(); }
    void add(InstrumentGraph& source) { jobs.push_back(&source); }
    void process(RenderPool* pool, int frames);

private:
    void render(int index) noexcept override;

    std::vector<InstrumentGraph*> jobs;
    int count = 0;
};

}
