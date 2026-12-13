#include <chrono>
#include <fstream>
#include <stdexcept>

#include "GraphRun.h"
#include "RealtimeDiagnostics.h"
#include "Runtime/RealtimeGraphRenderer.h"

namespace CycleV2 {
namespace {

constexpr int rate = 48000;
constexpr int block = 256;
constexpr int warmup = 16;
constexpr int blocks = 128;
using Clock = std::chrono::steady_clock;

void schedule(RealtimeMidiEventQueue& queue, int voices, double timestamp) {
    if (voices < 1 || voices > (int) RealtimeGraphRenderer::voiceCount) {
        throw std::runtime_error("Invalid polyphony");
    }
    for (int i = 0; i < voices; ++i) {
        const int note = 48 + i * 3;
        if (!queue.enqueue(juce::MidiMessage::noteOn(1, note, 0.8f), MidiEventSource::PerformanceKeyboard, timestamp)) {
            throw std::runtime_error("MIDI queue full");
        }
    }
}

struct GraphRun {
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    AudioPerformanceMetrics metrics;
    AudioPerformanceMetrics::RealtimeSample sample;
    juce::AudioBuffer<float> output { 2, block * blocks };

    void render(int index, const std::string& mode);
    void measure(const std::string& mode, const std::string& destination);
    void trace(int voices);
    void writeResults(const std::string& destination, int64_t nanoseconds, RealtimeOperations counts);
};

void GraphRun::render(int index, const std::string& mode) {
    const int start = index * block;
    const int offset = std::max(0, index - warmup) % blocks * block;
    float* channels[] { output.getWritePointer(0, offset), output.getWritePointer(1, offset) };
    const bool measured = metrics.beginRealtimeSample(sample, block, rate);
  #if __has_include("Runtime/NodePerformance.h")
    if (mode == "stages") {
        sample.nodes.enabled = false;
    }
  #endif
    renderer.process(queue, channels, 2, block, rate, (double) start / rate,
            measured ? &sample : nullptr);
    if (measured) {
        metrics.publishRealtimeSample(sample);
    }
}

void GraphRun::trace(int voices) {
    const auto end = Clock::now() + std::chrono::seconds(12);
    for (int i = 0; Clock::now() < end; ++i) {
        if (i % blocks == 0) {
            renderer.resetVoices(true);
            schedule(queue, voices, (double) i * block / rate);
        }
        render(i, "off");
    }
}

void GraphRun::measure(const std::string& mode, const std::string& destination) {
    for (int i = 0; i < warmup; ++i) {
        render(i, mode);
    }
    if (mode != "off") {
        metrics.resetAndEnable();
    }
    RealtimeOperations counts;
    const auto start = Clock::now();
    {
        ScopedRealtimeDiagnostics diagnostics;
        for (int i = warmup; i < warmup + blocks; ++i) {
            render(i, mode);
        }
        counts = diagnostics.operations;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    writeResults(destination, elapsed.count(), counts);
}

void GraphRun::writeResults(const std::string& destination, int64_t nanoseconds, RealtimeOperations counts) {
    metrics.serviceNonRealtime();
    auto report = metrics.toVar();
    report.getDynamicObject()->setProperty("nsPerBlock", (double) nanoseconds / blocks);
    report.getDynamicObject()->setProperty("allocations", (int) counts.allocations);
    report.getDynamicObject()->setProperty("deallocations", (int) counts.deallocations);
  #if defined(__APPLE__)
    report.getDynamicObject()->setProperty("locks", (int) counts.locks);
    report.getDynamicObject()->setProperty("waits", (int) counts.waits);
  #endif
    std::ofstream json(destination + ".json");
    json.exceptions(std::ios::badbit | std::ios::failbit);
    json << juce::JSON::toString(report).toStdString();
    std::ofstream pcm(destination, std::ios::binary);
    pcm.exceptions(std::ios::badbit | std::ios::failbit);
    for (int channel : { 0, 1 }) {
        pcm.write(reinterpret_cast<const char*>(output.getReadPointer(channel)), block * blocks * sizeof(float));
    }
}

}

void runGraph(GraphExecutionPlan plan, int voices, const std::string& mode,
        const std::string& destination) {
    AudioExecutionSpec spec;
    spec.maximumFrameCount = block;
    spec.sampleRate = rate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(std::move(plan), 1, spec);
    if (prepared == nullptr) {
        throw std::runtime_error("Graph preparation failed");
    }
    auto run = std::make_unique<GraphRun>();
    run->renderer.setPreparedGraph(prepared.get());
    run->renderer.setRandomSeedForTesting(42);
    run->renderer.setVolumeEnvelopeClockSampleRate(rate);
    if (mode == "trace") {
        run->trace(voices);
        return;
    }
    schedule(run->queue, voices, 0);
    run->measure(mode, destination);
}

}
