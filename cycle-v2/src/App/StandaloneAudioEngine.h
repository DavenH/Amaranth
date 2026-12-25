#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <memory>
#include <vector>

#include <Audio/AudioCallbackCapture.h>
#include <Audio/PitchedSample.h>

#include "Runtime/RealtimeGraphRenderer.h"

namespace CycleV2 {

class StandaloneAudioEngine final :
        public juce::AudioIODeviceCallback
    ,   public juce::MidiInputCallback
    ,   public MidiEventSink
    ,   private juce::Timer {
public:
    struct Status {
        bool deviceReady {};
        juce::String deviceName;
        juce::String error;
        double sampleRate {};
        int blockSize {};
        uint64_t preparationRevision {};
        RealtimeGraphRenderer::Diagnostics renderer;
    };

    using LiveCapture = AudioCallbackCapture::Result;

    StandaloneAudioEngine();
    ~StandaloneAudioEngine() override;

    bool start();
    void stop();
    bool publishGraph(GraphExecutionPlan plan, uint64_t revision);
    void setPlaybackTempo(double bpm) override;
    void setVoiceDurationSeconds(float durationSeconds);
    Status status() const;
    PlaybackCursorFrame playbackCursors(const juce::String& nodeId);
    juce::var audioPerformance();
    void resetAudioPerformance();
    LiveCapture captureLiveAudio(int durationMs);
    bool startReferenceAudition(const PitchedSample& sample);
    void stopReferenceAudition();
    // Audition requests and source readback belong to the message thread.
    const juce::String& referenceAuditionSourcePath() const { return referenceAuditionPath; }
    bool isReferenceAuditioningFile(const juce::String& path) const;
    bool isReferenceAuditioning() const {
        return referencePlaying.load(std::memory_order_acquire);
    }

    bool enqueueMidiMessage(
            const juce::MidiMessage& message,
            MidiEventSource source) override;
    bool enqueueMidiMessageAt(
            const juce::MidiMessage& message,
            MidiEventSource source,
            double timestampSeconds) override;
    void releaseMidiSource(MidiEventSource source) override;
    void setMidiRecordingEnabled(bool enabled) { midiRecordingEnabled.store(enabled); }
    bool dequeueRecordedMidi(RealtimeMidiEvent& event) {
        return recordedMidiEvents.dequeue(event);
    }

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
    void adoptPendingGraph();
    void reclaimGraph(PreparedGraph* graph);
    void renderReferenceAudition(
            float* const* outputChannelData,
            int outputChannelCount,
            int frameCount);
    double currentTimeSeconds() const;

    juce::String referenceAuditionPath;
    std::unique_ptr<juce::PropertiesFile> deviceProperties;
    juce::AudioDeviceManager deviceManager;
    RealtimeMidiEventQueue midiEvents;
    RealtimeMidiEventQueue recordedMidiEvents;
    std::atomic<bool> midiRecordingEnabled {};
    RealtimeGraphRenderer renderer;
    AudioPerformanceMetrics audioPerformanceMetrics;
    AudioPerformanceMetrics::RealtimeSample realtimePerformanceSample;
    std::vector<std::unique_ptr<PreparedGraph>> graphOwners;
    std::atomic<PreparedGraph*> pendingGraph {};
    std::atomic<PreparedGraph*> retiredGraph {};
    PreparedGraph* activeGraph {};

    struct PreparedReference {
        juce::String sourcePath;
        double outputSampleRate {};
        std::vector<float> left;
        std::vector<float> right;
    };
    std::vector<std::unique_ptr<PreparedReference>> referenceOwners;
    std::atomic<PreparedReference*> pendingReference {};
    PreparedReference* activeReference {};
    size_t referencePosition {};
    std::atomic<bool> referenceStopRequested {};
    std::atomic<bool> referencePlaying {};

    std::atomic<bool> ready {};
    double playbackTempo { PresetMidiSequence::defaultTempoBpm };
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> currentBlockSize { 512 };
    std::atomic<uint64_t> devicePreparationRevision { 1 };
    AudioCallbackCapture liveCapture;
    juce::String currentDeviceName;
    juce::String deviceError;
};

}
