#include "Playback/InstrumentGraph.h"

namespace Daw {

using namespace juce;

void InstrumentGraph::keepInstrument(NodeID id) {
    for (int i = getNumNodes(); --i >= 0;) {
        const auto node = getNode(i)->nodeID;
        if (node != id) {
            removeNode(node, UpdateKind::none);
        }
    }
}

void InstrumentGraph::prepareToPlay(double rate, int block) {
    scratch.setSize(2, block);
    events.ensureSize(32768);
    AudioProcessorGraph::prepareToPlay(rate, block);
}

void InstrumentGraph::render(int frames) noexcept {
    AudioBuffer<float> segment(scratch.getArrayOfWritePointers(), 2, frames);
    segment.clear();
    events.clear();
    const auto start = Time::getHighResolutionTicks();
    AudioProcessorGraph::processBlock(segment, events);
    ticks += (Time::getHighResolutionTicks() - start - ticks) / 16;
    rendered = true;
}

void InstrumentGraph::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) {
    if (!rendered) {
        AudioProcessorGraph::processBlock(buffer, midi);
        return;
    }
    for (int ch = 0; ch < 2; ++ch) {
        buffer.copyFrom(ch, 0, scratch, ch, 0, buffer.getNumSamples());
    }
    rendered = false;
}

void InstrumentBatch::render(int index) noexcept {
    jobs[index]->render(count);
}

void InstrumentBatch::process(RenderPool* pool, int frames) {
    if (!pool || pool->threadCount() < 2 || jobs.size() < 2) {
        return;
    }
    count = frames;
    if (pool->submit(*this, (int) jobs.size())) {
        // The caller has already claimed all remaining work. Only jobs
        // actively rendering on workers can still own buffers here.
        while (!pool->finished()) {
            Thread::yield();
        }

        // One linear pass moves the most expensive source to the caller.
        // Job order converges over successive blocks without changing mix order.
        for (size_t i = jobs.size() - 1; i > 0; --i) {
            if (jobs[i]->cost() > jobs[i - 1]->cost()) {
                std::swap(jobs[i], jobs[i - 1]);
            }
        }
    }
}

}
