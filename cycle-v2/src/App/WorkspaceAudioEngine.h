#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <memory>
#include <vector>

#include <Audio/AudioCallbackCapture.h>
#include <Audio/PitchedSample.h>

#include "Runtime/RealtimeGraphRenderer.h"

namespace CycleV2 {

class WorkspaceAudioEngine : public MidiEventSink {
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

protected:
    void setPlaybackFormat(double sampleRate, int blockSize);
    void enqueueHardwareMidi(const juce::MidiMessage& message, double blockStart, double offset);
    virtual void adoptPendingGraph() {}
    void renderBlock(float* const* channels, int channelCount, int frameCount, double startSeconds);
    void resetReferences();
    virtual double eventTime(double timestampSeconds) const { return timestampSeconds; }
    static double currentTimeSeconds();

    RealtimeMidiEventQueue midiEvents;
    RealtimeMidiEventQueue recordedMidiEvents;
    std::atomic<bool> midiRecordingEnabled {};
    RealtimeGraphRenderer renderer;
    AudioPerformanceMetrics audioPerformanceMetrics;
    AudioPerformanceMetrics::RealtimeSample realtimePerformanceSample;
    std::atomic<bool> ready {};
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> currentBlockSize { 512 };
    std::atomic<uint64_t> devicePreparationRevision { 1 };
    juce::String currentDeviceName;
    juce::String deviceError;

private:
    void renderReferenceAudition(
            float* const* outputChannelData,
            int outputChannelCount,
            int frameCount);

    AudioCallbackCapture liveCapture;
    juce::String referenceAuditionPath;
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
};

}
