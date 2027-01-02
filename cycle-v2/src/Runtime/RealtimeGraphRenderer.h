#pragma once

#include <JuceHeader.h>

#include <Array/ScopedAlloc.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

#include "Runtime/AudioPerformanceMetrics.h"
#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/MidiControlState.h"
#include "Runtime/RealtimeMidiEventQueue.h"
#include "Runtime/VoiceNoteState.h"
#include "Runtime/VoicePlayback.h"

namespace CycleV2 {

class RealtimeGraphRenderer {
public:
    static constexpr size_t voiceCount = 8;

    struct PreparedGraph {
        uint64_t revision {};
        GraphExecutionPlan plan;
        AudioExecutionSpec spec;
        GraphAudioExecutor executor;
        ScopedAlloc<float> pitchRamps;
        bool monophonicLegato {};
        float portamentoSeconds {};
        uint64_t blockStorageValues {};
        uint64_t gridStorageValues {};
    };

    struct Diagnostics {
        uint64_t callbackCount {};
        uint64_t graphRevision {};
        size_t executionStepCount {};
        size_t oscillatorRegionCount {};
        size_t activeVoiceCount {};
        size_t droppedMidiEvents {};
        float peak {};
        float rms {};
        float leftPeak {};
        float rightPeak {};
        float monitorLeftPeak {};
        float monitorRightPeak {};
    };

    RealtimeGraphRenderer();

    static std::unique_ptr<PreparedGraph> prepareGraph(
            GraphExecutionPlan plan,
            uint64_t revision,
            const AudioExecutionSpec& spec);
    static float maximumVoiceDurationSeconds(const GraphExecutionPlan& plan);
    void setPreparedGraph(PreparedGraph* graph);
    void setSpectralStageCapture(CycleDsp::SpectralStageCaptureSink* capture) {
        spectralStageCapture = capture;
    }
    void setVoiceDurationSeconds(float durationSeconds);
    void setVolumeEnvelopeClockSampleRate(double sampleRate) {
        volumeEnvelopeClockSampleRate = jmax(0., sampleRate);
    }
    void setModWheel(float value) { midiControls.setController(1, value); }
    void setOutputGain(float gain) { outputGain = jmax(0.f, gain); }
    void setControlNoteOffset(int offset) {
        controlNoteOffset = jlimit(-127, 127, offset);
    }
    void setRandomSeedForTesting(int64_t seed) {
        deterministicRandomSeed = seed;
        hasDeterministicRandomSeed = true;
    }
    void setKeyScaleNoteOverride(int note) { keyScaleNoteOverride = jlimit(-1, 127, note); }
    // Renderer-owning thread only; captures the current allocator state at this event time.
    VoicePlaybackFrame voicePlaybackFrame(double timeSeconds) const;
    uint64_t process(
            RealtimeMidiEventQueue& events,
            float* const* outputChannels,
            int outputChannelCount,
            int frameCount,
            double sampleRate,
            double callbackStartSeconds,
            AudioPerformanceMetrics::RealtimeSample* performanceSample = nullptr,
            VoicePlaybackCapture* playback = nullptr);
    void resetVoices(bool resetControls);
    PlaybackCursorExchange& playbackCursors() { return cursorExchange; }
    const PlaybackCursorExchange& playbackCursors() const { return cursorExchange; }
    Diagnostics diagnostics(const RealtimeMidiEventQueue& events) const {
        return {
                callbackCounter.load(std::memory_order_acquire),
                activeRevision.load(std::memory_order_acquire),
                activeExecutionStepCount.load(std::memory_order_acquire),
                activeOscillatorRegionCount.load(std::memory_order_acquire),
                activeVoices.load(std::memory_order_acquire),
                events.droppedEventCount(),
                outputPeak.load(std::memory_order_acquire),
                outputRms.load(std::memory_order_acquire),
                outputLeftPeak.load(std::memory_order_acquire),
                outputRightPeak.load(std::memory_order_acquire),
                monitorLeftPeak.load(std::memory_order_acquire),
                monitorRightPeak.load(std::memory_order_acquire)
        };
    }

private:
    struct MidiSchedulingOperationCounts {
        uint16_t dequeuedEvents {};
        uint16_t sortedItems {};
        uint16_t compactedItems {};
    };

    struct Voice {
        AudioVoiceContext context;
        PlaybackCursorCapture playbackCursor;
        MidiEventSource source { MidiEventSource::PerformanceKeyboard };
        uint64_t startOrder {};
        int midiChannel { 1 };
        int noteNumber { 60 };
        int blockStartNote { 60 };
        int oscillatorNoteNumber { 60 };
        float velocity { 1.f };
        float normalizedTime {};
        double startedAtSeconds {};
        double releasedAtSeconds {};
        bool active {};
        bool released {};
        VoiceNoteState notes;
        MidiControlState::UtilityRelease utilityRelease;
        size_t pitchRenderedThrough {};
    };

    void beginBlock();
    MidiSchedulingOperationCounts consumeEvents(
            RealtimeMidiEventQueue& queue,
            int frameCount,
            double sampleRate,
            double callbackStartSeconds,
            VoicePlaybackCapture* playback);
    void capturePlaybackBefore(VoicePlaybackCapture* playback, size_t sampleOffset);
    void applyEvent(const RealtimeMidiEvent& event, size_t sampleOffset);
    void endVoice(Voice& voice, size_t sampleOffset, NoteLifecycleType type);
    void endSource(MidiEventSource source, size_t sampleOffset, NoteLifecycleType type, int channel = 0);
    Voice& allocateVoice(const RealtimeMidiEvent& event, size_t sampleOffset);
    void retargetVoice(Voice& voice, int noteNumber, size_t sampleOffset);
    void renderPitchThrough(Voice& voice, size_t sampleOffset);
    size_t glideSamples() const;
    void renderVoices(
            float* const* outputChannels,
            int outputChannelCount,
            int frameCount,
            double sampleRate,
            AudioPerformanceMetrics::RealtimeSample* performanceSample);
    void publishMetrics(
            float* const* outputChannels,
            int outputChannelCount,
            int frameCount);

    static constexpr size_t maximumEventsPerChannel = 128;
    static constexpr size_t maximumScheduledEvents = RealtimeMidiEventQueue::capacity * 2;

    PlaybackCursorExchange cursorExchange;
    PreparedGraph* preparedGraph {};
    CycleDsp::SpectralStageCaptureSink* spectralStageCapture {};
    std::array<Voice, voiceCount> voices;
    std::array<std::array<std::array<uint16_t, 128>, 16>, RealtimeMidiEventQueue::sourceCount> pendingStolenNoteOffs {};
    MidiControlState midiControls;
    std::array<float, MidiControlState::channelCount> pitchBends {};
    std::array<RealtimeMidiEvent, maximumScheduledEvents> scheduledEvents;
    size_t scheduledEventCount {};
    uint32_t patternPlaybackGeneration {};
    uint64_t nextVoiceOrder {};
    std::atomic<float> voiceDurationOverrideSeconds {};
    double volumeEnvelopeClockSampleRate {};
    double currentSampleRate { 44100.0 };
    double currentBlockStartSeconds {};
    float outputGain { 1.f };
    int64_t deterministicRandomSeed {};
    bool hasDeterministicRandomSeed {};
    int controlNoteOffset {};
    int keyScaleNoteOverride { -1 };

    std::atomic<uint64_t> callbackCounter {};
    std::atomic<uint64_t> activeRevision {};
    std::atomic<size_t> activeExecutionStepCount {};
    std::atomic<size_t> activeOscillatorRegionCount {};
    std::atomic<size_t> activeVoices {};
    std::atomic<float> outputPeak {};
    std::atomic<float> outputRms {};
    std::atomic<float> outputLeftPeak {};
    std::atomic<float> outputRightPeak {};
    std::atomic<float> monitorLeftPeak {};
    std::atomic<float> monitorRightPeak {};
};

}
