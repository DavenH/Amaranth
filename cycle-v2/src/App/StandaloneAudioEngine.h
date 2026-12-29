#pragma once

#include "App/WorkspaceAudioEngine.h"

namespace CycleV2 {

class StandaloneAudioEngine final :
        public juce::AudioIODeviceCallback
    ,   public juce::MidiInputCallback
    ,   public WorkspaceAudioEngine
    ,   private juce::Timer {
public:
    StandaloneAudioEngine();
    ~StandaloneAudioEngine() override;

    bool start();
    void stop();
    bool publishGraph(GraphExecutionPlan plan, uint64_t revision);
    void setPlaybackTempo(double bpm) override;

    void audioDeviceIOCallbackWithContext(
            const float* const* inputChannelData,
            int inputChannelCount,
            float* const* outputChannelData,
            int outputChannelCount,
            int frameCount,
            const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void handleIncomingMidiMessage(
            juce::MidiInput* source,
            const juce::MidiMessage& message) override;

private:
    using PreparedGraph = RealtimeGraphRenderer::PreparedGraph;

    void timerCallback() override;
    void adoptPendingGraph() override;
    void reclaimGraph(PreparedGraph* graph);

    std::unique_ptr<juce::PropertiesFile> deviceProperties;
    juce::AudioDeviceManager deviceManager;
    std::vector<std::unique_ptr<PreparedGraph>> graphOwners;
    std::atomic<PreparedGraph*> pendingGraph {};
    std::atomic<PreparedGraph*> retiredGraph {};
    PreparedGraph* activeGraph {};

    double playbackTempo { PresetMidiSequence::defaultTempoBpm };
};

}
