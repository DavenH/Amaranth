#pragma once

#include "Runtime/AudioProcessTypes.h"
#include "Runtime/NodeDspConfiguration.h"
#include "Runtime/NodeModuleRegistry.h"

#include <memory>

namespace CycleV2 {

class CycleEnvelopePlaybackSource;

class NodeAudioProcessor {
public:
    virtual ~NodeAudioProcessor() = default;

    virtual AudioModuleRole role() const = 0;
    virtual void prepareExecution(const AudioExecutionSpec& spec);
    virtual void adoptConfiguration(const PublishedNodeConfiguration& configuration);
    virtual void prepareTempo(double) {}
    virtual bool serviceNonRealtimePreparation();
    virtual bool isVoiceActive() const;
    virtual const CycleEnvelopePlaybackSource* cycleEnvelopePlaybackSource() const;
    virtual const SignalTraversalGrid* probeTraversalGrid(
            const AudioProcessContext& context,
            size_t outputIndex) const;
    virtual void process(AudioProcessContext& context) = 0;
};

class NodeAudioProcessorFactory {
public:
    std::unique_ptr<NodeAudioProcessor> create(AudioModuleRole role) const;
};

}
