#include "App/WorkspaceAudioEngine.h"

#include <algorithm>

#include <Algo/Resampling.h>
#include <Array/Buffer.h>

namespace CycleV2 {

using namespace juce;

PlaybackCursorFrame WorkspaceAudioEngine::playbackCursors(const String& nodeId) {
    const uint64_t key = nodeId.isEmpty() ? 0 : (uint64_t) nodeId.hashCode64();
    renderer.playbackCursors().request(key);
    const auto frame = renderer.playbackCursors().read();
    return frame.nodeKey == key ? frame : PlaybackCursorFrame {};
}

void WorkspaceAudioEngine::resetReferences() {
    activeReference = nullptr;
    pendingReference.store(nullptr, std::memory_order_release);
    referenceOwners.clear();
    referencePlaying.store(false, std::memory_order_release);
}

void WorkspaceAudioEngine::setVoiceDurationSeconds(float durationSeconds) {
    renderer.setVoiceDurationSeconds(durationSeconds);
}

WorkspaceAudioEngine::Status WorkspaceAudioEngine::status() const {
    return {
            ready.load(std::memory_order_acquire),
            currentDeviceName,
            deviceError,
            currentSampleRate.load(std::memory_order_acquire),
            currentBlockSize.load(std::memory_order_acquire),
            devicePreparationRevision.load(std::memory_order_acquire),
            renderer.diagnostics(midiEvents)
    };
}

var WorkspaceAudioEngine::audioPerformance() {
    audioPerformanceMetrics.serviceNonRealtime();
    return audioPerformanceMetrics.toVar();
}

void WorkspaceAudioEngine::resetAudioPerformance() {
    audioPerformanceMetrics.resetAndEnable();
}

WorkspaceAudioEngine::LiveCapture WorkspaceAudioEngine::captureLiveAudio(
        int durationMs) {
    const double sampleRate = currentSampleRate.load(std::memory_order_acquire);
    if (!ready.load(std::memory_order_acquire)
            || !liveCapture.begin(sampleRate, durationMs)) {
        return {};
    }

    const uint32 timeoutMs = (uint32) jlimit(100, 5000, durationMs * 2 + 500);
    return liveCapture.waitForCompletion((int) timeoutMs);
}

bool WorkspaceAudioEngine::startReferenceAudition(const PitchedSample& sample) {
    if (sample.size() == 0 || sample.samplerate <= 0) {
        return false;
    }
    const double rate = currentSampleRate.load(std::memory_order_acquire);
    if (rate <= 0.0) {
        return false;
    }
    const auto found = std::find_if(referenceOwners.begin(), referenceOwners.end(),
            [&](const auto& owner) {
                return owner->sourcePath == sample.lastLoadedFilePath
                        && owner->outputSampleRate == rate;
            });
    referenceAuditionPath = sample.lastLoadedFilePath;
    if (found != referenceOwners.end()) {
        referenceStopRequested.store(false, std::memory_order_release);
        pendingReference.store(found->get(), std::memory_order_release);
        referencePlaying.store(true, std::memory_order_release);
        return true;
    }

    auto prepared = std::make_unique<PreparedReference>();
    prepared->sourcePath = sample.lastLoadedFilePath;
    prepared->outputSampleRate = rate;
    const int count = juce::jmax(2,
            juce::roundToInt((double) sample.size() * rate / sample.samplerate));
    prepared->left.resize((size_t) count);
    prepared->right.resize((size_t) count);
    Resampling::linResample(sample.audio.left,
            Buffer<float>(prepared->left.data(), count));
    const Buffer<float> right = sample.audio.numChannels > 1
            ? sample.audio.right : sample.audio.left;
    Resampling::linResample(right,
            Buffer<float>(prepared->right.data(), count));

    PreparedReference* pointer = prepared.get();
    referenceOwners.push_back(std::move(prepared));
    referenceStopRequested.store(false, std::memory_order_release);
    pendingReference.store(pointer, std::memory_order_release);
    referencePlaying.store(true, std::memory_order_release);
    return true;
}

bool WorkspaceAudioEngine::isReferenceAuditioningFile(const juce::String& path) const {
    return isReferenceAuditioning() && referenceAuditionPath == path;
}

void WorkspaceAudioEngine::stopReferenceAudition() {
    referenceStopRequested.store(true, std::memory_order_release);
    referencePlaying.store(false, std::memory_order_release);
}

bool WorkspaceAudioEngine::enqueueMidiMessage(
        const MidiMessage& message,
        MidiEventSource source) {
    return enqueueMidiMessageAt(message, source, currentTimeSeconds());
}

bool WorkspaceAudioEngine::enqueueMidiMessageAt(
        const MidiMessage& message,
        MidiEventSource source,
        double timestampSeconds) {
    if (midiRecordingEnabled.load(std::memory_order_relaxed)) {
        recordedMidiEvents.enqueue(message, source, timestampSeconds);
    }
    return midiEvents.enqueue(message, source, eventTime(timestampSeconds));
}

void WorkspaceAudioEngine::releaseMidiSource(MidiEventSource source) {
    if (source == MidiEventSource::PatternPlayback) {
        midiEvents.cancelSource(source);
    }
    const double timestamp = eventTime(currentTimeSeconds());
    for (int channel = 1; channel <= 16; ++channel) {
        midiEvents.enqueue(
                source == MidiEventSource::PatternPlayback
                        ? MidiMessage::allSoundOff(channel)
                        : MidiMessage::allNotesOff(channel),
                source,
                timestamp);
    }
}

void WorkspaceAudioEngine::setPlaybackFormat(double sampleRate, int blockSize) {
    currentSampleRate.store(sampleRate, std::memory_order_release);
    currentBlockSize.store(blockSize, std::memory_order_release);
    devicePreparationRevision.fetch_add(1, std::memory_order_acq_rel);
}

void WorkspaceAudioEngine::enqueueHardwareMidi(const MidiMessage& message, double blockStart, double offset) {
    if (midiRecordingEnabled.load(std::memory_order_relaxed)) {
        recordedMidiEvents.enqueue(message, MidiEventSource::Hardware, currentTimeSeconds() + offset);
    }
    midiEvents.enqueue(message, MidiEventSource::Hardware, blockStart + offset);
}

void WorkspaceAudioEngine::renderBlock(
        float* const* outputChannelData,
        int outputChannelCount,
        int frameCount,
        double startSeconds) {
    AudioPerformanceMetrics::RealtimeSample* measuredSample
            = audioPerformanceMetrics.beginRealtimeSample(
                    realtimePerformanceSample,
                    frameCount,
                    currentSampleRate.load(std::memory_order_relaxed))
            ? &realtimePerformanceSample
            : nullptr;
    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                measuredSample,
                AudioPerformanceMetrics::Stage::GraphAdoption);
        adoptPendingGraph();
    }
    const uint64_t callback = renderer.process(
            midiEvents,
            outputChannelData,
            outputChannelCount,
            frameCount,
            currentSampleRate.load(std::memory_order_relaxed),
            startSeconds,
            measuredSample);
    renderReferenceAudition(outputChannelData, outputChannelCount, frameCount);

    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                measuredSample,
                AudioPerformanceMetrics::Stage::LiveCapture);
        liveCapture.append(
                outputChannelData,
                outputChannelCount,
                frameCount,
                callback);
    }
    if (measuredSample != nullptr) {
        audioPerformanceMetrics.publishRealtimeSample(*measuredSample);
    }
}

void WorkspaceAudioEngine::renderReferenceAudition(
        float* const* outputChannelData,
        int outputChannelCount,
        int frameCount) {
    if (referenceStopRequested.exchange(false, std::memory_order_acq_rel)) {
        activeReference = nullptr;
        pendingReference.store(nullptr, std::memory_order_release);
        referencePlaying.store(false, std::memory_order_release);
        return;
    }
    if (PreparedReference* pending = pendingReference.exchange(
                nullptr, std::memory_order_acq_rel)) {
        activeReference = pending;
        referencePosition = 0;
    }
    if (activeReference == nullptr || outputChannelCount <= 0) {
        return;
    }

    const size_t remaining = activeReference->left.size() - referencePosition;
    const int count = (int) juce::jmin((size_t) frameCount, remaining);
    if (count > 0) {
        if (outputChannelData[0] != nullptr) {
            Buffer<float>(activeReference->left.data() + referencePosition, count)
                    .copyTo(Buffer<float>(outputChannelData[0], count));
        }
        if (outputChannelCount > 1 && outputChannelData[1] != nullptr) {
            Buffer<float>(activeReference->right.data() + referencePosition, count)
                    .copyTo(Buffer<float>(outputChannelData[1], count));
        }
        referencePosition += (size_t) count;
    }
    if (referencePosition >= activeReference->left.size()) {
        activeReference = nullptr;
        referencePlaying.store(false, std::memory_order_release);
    }
}

double WorkspaceAudioEngine::currentTimeSeconds() {
    return Time::getMillisecondCounterHiRes() / 1000.0;
}

}
