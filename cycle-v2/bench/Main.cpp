#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

#include "Graph/GraphSerializer.h"
#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/NodeAudioProcessor.h"
#include "Runtime/OfflineGraphAudioRenderer.h"
#include "RealtimeDiagnostics.h"
#include "GraphRun.h"
#include "PresetLevelProbe.h"

namespace CycleV2 {
namespace {

using Stereo = std::array<std::vector<float>, 2>;
using Clock = std::chrono::steady_clock;

void writeAudio(const std::string& path, const Stereo& audio) {
    std::ofstream stream(path, std::ios::binary);
    stream.exceptions(std::ios::badbit | std::ios::failbit);
    for (const auto& channel : audio) {
        stream.write(reinterpret_cast<const char*>(channel.data()), channel.size() * sizeof(float));
    }
}

GraphExecutionPlan loadPreset(const char* path) {
    const auto loaded = GraphSerializer().loadJsonString(juce::File(path).loadFileAsString());
    if (!loaded.succeeded()) {
        throw std::runtime_error(loaded.issues.front().message.toStdString());
    }
    auto compiled = GraphCompiler().compile(loaded.graph);
    if (!compiled.succeeded()) {
        throw std::runtime_error("Preset compilation failed");
    }
    return std::move(compiled.plan);
}

void renderInput(GraphExecutionPlan plan, int rate, int frames, const char* output) {
    OfflineGraphAudioRequest request;
    request.sampleRate = rate;
    request.sampleCount = frames;
    request.hasRandomSeed = true;
    request.randomSeed = 42;
    for (int note : { 48, 55, 64 }) {
        request.events.push_back({ 0, juce::MidiMessage::noteOn(1, note, 0.8f) });
        request.events.push_back({ request.sampleCount * 3 / 4, juce::MidiMessage::noteOff(1, note) });
    }
    std::stable_sort(request.events.begin(), request.events.end(), [](const auto& a, const auto& b) {
        return a.sampleOffset < b.sampleOffset;
    });
    auto result = OfflineGraphAudioRenderer::render(std::move(plan), 1, request);
    if (!result.succeeded || result.droppedMidiEvents != 0) {
        throw std::runtime_error("Preset render failed " + result.error.toStdString());
    }
    writeAudio(output, result.channels);
}

void renderLevels(GraphExecutionPlan plan, const char* pitches, const char* output) {
    using namespace PresetLevelProbe;
    const auto midi = events(pitches, 0);
    if (midi.isEmpty()) {
        throw std::runtime_error("Invalid MIDI notes");
    }
    OfflineGraphAudioRequest request;
    request.sampleRate = rate;
    request.blockSize = block;
    request.sampleCount = (warmup + blocks) * block;
    request.voiceDurationSeconds = 0.f;
    request.hasRandomSeed = true;
    request.randomSeed = seed;
    // The final clip follows this gain. Restore the scale after rendering.
    request.outputGain = attenuation;
    for (const auto event : midi) {
        request.events.push_back({ (size_t) event.samplePosition, event.getMessage() });
    }
    auto result = OfflineGraphAudioRenderer::render(std::move(plan), 1, request);
    if (!result.succeeded || result.droppedMidiEvents != 0) {
        throw std::runtime_error("Preset render failed " + result.error.toStdString());
    }
    for (auto& channel : result.channels) {
        channel.erase(channel.begin(), channel.begin() + warmup * block);
        Buffer<float> samples(channel.data(), (int) channel.size());
        if (samples.max() >= 1.f || samples.min() <= -1.f) {
            throw std::runtime_error("Level probe exceeded measurement range");
        }
        samples.mul(1.f / attenuation);
    }
    writeAudio(output, result.channels);
}

struct Scenario {
    AudioModuleRole role;
    std::array<std::vector<NodeParameter>, 3> states;
};

Scenario scenarioFor(const std::string& name) {
    if (name == "compressor") {
        return { AudioModuleRole::Compressor, {{
            { { "threshold", "Threshold", "-20" }, { "ratio", "Ratio", "4" } },
            { { "ratio", "Ratio", "1" }, { "makeup", "Makeup", "3" } },
            { { "enabled", "Enabled", "false" } }
        }} };
    }
    if (name == "gain") {
        return { AudioModuleRole::Gain, {{
            { { "gain", "Gain", "0.4" } },
            { { "gain", "Gain", "0.8" } },
            { { "gain", "Gain", "0" } }
        }} };
    }
    throw std::runtime_error("Unknown processor " + name);
}

class PreparedRun {
public:
    PreparedRun(const Scenario& scenario, int rate, size_t frames, size_t block, const std::string& path);
    void process(bool automate, Stereo* capture);
    void measure(bool automate, const std::string& path, int repetitions);

private:
    std::unique_ptr<NodeAudioProcessor> processor;
    std::array<PublishedNodeConfiguration, 3> states;
    std::vector<SignalPayload> inputs;
    SignalPayload output;
    AudioProcessContext context;
};

PreparedRun::PreparedRun(const Scenario& scenario, int rate, size_t frames, size_t block,
        const std::string& path) :
        processor(NodeAudioProcessorFactory().create(scenario.role))
    ,   inputs(frames / block) {
    AudioExecutionSpec spec { block, (double) rate, ChannelLayout::LinkedStereo, PortDomain::TimeSignal };
    for (size_t i = 0; i < states.size(); ++i) {
        auto config = NodeDspConfigurationFactory().create(scenario.role, scenario.states[i], {}, spec);
        if (!processor || !config) {
            throw std::runtime_error("Processor configuration unavailable");
        }
        states[i] = { i + 1, String((int) i), config };
    }
    processor->adoptConfiguration(states[0]);
    processor->prepareExecution(spec);

    context.frameCount = block;
    context.captureTraversalGrid = false;
    context.timing.sampleRate = rate;
    context.inputViews.push_back(nullptr);
    context.outputs.prepare(1);
    context.outputPorts.push_back({ "out", spec.domain, spec.channelLayout });
    output = makeOutputPayload(context.outputPorts.front(), block);
    context.outputViews.push_back(&output);

    std::ifstream stream(path, std::ios::binary);
    stream.exceptions(std::ios::badbit | std::ios::failbit);
    for (int channel : { 0, 1 }) {
        for (auto& input : inputs) {
            input.domain = spec.domain;
            input.channelLayout = spec.channelLayout;
            auto& samples = channel == 0 ? input.block.samples : input.secondaryBlock.samples;
            samples.resize(block);
            stream.read(reinterpret_cast<char*>(samples.data()), block * sizeof(float));
        }
    }
}

void PreparedRun::process(bool automate, Stereo* capture) {
    const size_t block = context.frameCount;
    const size_t quarter = inputs.size() / 4;
    for (size_t i = 0; i < inputs.size(); ++i) {
        if (automate && i != 0 && i % quarter == 0) {
            processor->adoptConfiguration(states[(i / quarter) % states.size()]);
        }
        context.inputViews[0] = &inputs[i];
        context.outputs.clear();
        processor->process(context);
        if (context.outputs.size() != 1) {
            throw std::runtime_error("Expected one processor output");
        }
        output = std::move(context.outputs.front());
        if (capture != nullptr) {
            for (int channel : { 0, 1 }) {
                const auto& samples = channel == 0 ? output.block.samples : output.secondaryBlock.samples;
                if (samples.size() != block) {
                    throw std::runtime_error("Expected stereo block");
                }
                std::copy_n(samples.data(), block, (*capture)[channel].data() + i * block);
            }
        }
    }
}

void PreparedRun::measure(bool automate, const std::string& path, int repetitions) {
    Stereo capture;
    for (auto& channel : capture) {
        channel.resize(inputs.size() * context.frameCount);
    }
    RealtimeOperations counts;
    {
        ScopedRealtimeDiagnostics diagnostics;
        process(automate, &capture);
        counts = diagnostics.operations;
    }
    process(automate, nullptr);
    const auto start = Clock::now();
    for (int i = 0; i < repetitions; ++i) {
        process(automate, nullptr);
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    if (path != "-") {
        writeAudio(path, capture);
    }
    std::cout << elapsed.count() << ' ' << inputs.size() << ' ' << counts.allocations
              << ' ' << counts.deallocations << ' ' << counts.locks << ' ' << counts.waits << std::endl;
}

void run(const Scenario& scenario) {
    int rate;
    int frames;
    int block;
    int repetitions;
    bool automate;
    std::string input;
    std::string output;
    while (std::cin >> rate >> frames >> block >> automate >> repetitions >> input >> output) {
        if (rate <= 0 || frames <= 0 || block <= 0 || block > 8192 || frames % (4 * block) != 0
                || repetitions <= 0) {
            throw std::runtime_error("Invalid workload");
        }
        PreparedRun(scenario, rate, frames, block, input).measure(automate, output, repetitions);
    }
}

}
}

int main(int argc, char** argv) {
    try {
        if (argc == 5 && std::string(argv[1]) == "levels") {
            CycleV2::renderLevels(CycleV2::loadPreset(argv[2]), argv[3], argv[4]);
        } else if (argc == 6 && std::string(argv[1]) == "render") {
            CycleV2::renderInput(CycleV2::loadPreset(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]), argv[5]);
        } else if (argc == 6 && std::string(argv[1]) == "graph") {
            CycleV2::runGraph(CycleV2::loadPreset(argv[2]), std::stoi(argv[3]), argv[4], argv[5]);
        } else if (argc == 2) {
            CycleV2::run(CycleV2::scenarioFor(argv[1]));
        } else {
            return 2;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}
