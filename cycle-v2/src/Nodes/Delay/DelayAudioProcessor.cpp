#include <array>
#include <atomic>

#include "Nodes/Delay/DelaySignalProcessor.h"
#include "Runtime/AudioProcessorFactories.h"
#include "Runtime/NodeAudioProcessorSupport.h"

namespace CycleV2 {

namespace {

class DelayAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::Delay; }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        configuration = std::dynamic_pointer_cast<const DelayConfiguration>(published.value);
    }

    void prepareExecution(const AudioExecutionSpec& spec) override {
        timing.sampleRate = spec.sampleRate;
        timing.beatsPerMeasure = spec.beatsPerMeasure;
        prepareTempo(spec.bpm);
    }

    void prepareTempo(double bpm) override {
        if (configuration == nullptr || !configuration->enabled) {
            return;
        }

        timing.bpm = bpm;
        operations[writer].configure(*configuration, timing);
        writer = handoff.exchange(writer | ready, std::memory_order_acq_rel) & ~ready;
        operations[writer] = {};
    }

    void process(AudioProcessContext& context) override {
        if ((handoff.load(std::memory_order_acquire) & ready) != 0) {
            reader = handoff.exchange(reader, std::memory_order_acq_rel) & ~ready;
        }
        const bool enabled = configuration != nullptr && configuration->enabled;
        processUnaryEffect(operations[reader], processor, context, enabled);
    }

private:
    // The message thread owns writer and the audio thread owns reader. The
    // third slot carries either a new delay or a buffer returned for disposal.
    static constexpr unsigned ready = 4;
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::array<DelaySignalProcessor, 3> operations;
    unsigned reader {};
    unsigned writer { 1 };
    std::atomic<unsigned> handoff { 2 };
    AudioProcessTiming timing;
    UnarySignalProcessor processor;
    std::shared_ptr<const DelayConfiguration> configuration;
};

}

std::unique_ptr<NodeAudioProcessor> createDelayAudioProcessor() {
    return std::make_unique<DelayAudioProcessor>();
}

}
