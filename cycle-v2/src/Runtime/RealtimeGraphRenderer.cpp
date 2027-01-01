#include "Runtime/RealtimeGraphRenderer.h"

#include <Array/Buffer.h>

#include <algorithm>
#include <cmath>

#include "Nodes/Envelope/PreparedKeyEnvelopes.h"

namespace CycleV2 {

using namespace juce;

namespace {

float voiceDurationSecondsFor(
        const GraphExecutionPlan& plan,
        float durationOverride) {
    if (durationOverride > 0.f) {
        return jmax(durationOverride, 0.001f);
    }
    if (plan.oscillatorRegions.empty()) {
        return 1.f;
    }
    const String& contextNodeId = plan.oscillatorRegions.front().voiceContextNodeId;
    const auto context = std::find_if(
            plan.voiceContexts.begin(),
            plan.voiceContexts.end(),
            [&](const CompiledVoiceContext& candidate) {
                return candidate.nodeId == contextNodeId;
            });
    return context != plan.voiceContexts.end()
            ? jmax(context->voiceDurationSeconds, 0.001f)
            : 1.f;
}

}

RealtimeGraphRenderer::RealtimeGraphRenderer() {
    midiControls.prepare(maximumEventsPerChannel);
    for (auto& voice : voices) {
        voice.context.events.reserve(RealtimeMidiEventQueue::capacity * 2);
        // Commit the first event page before a chord activates every voice.
        voice.context.events.resize(1);
        voice.context.events.clear();
        voice.context.noteRetargets.reserve(RealtimeMidiEventQueue::capacity * 2);
        midiControls.prepareVoice(voice.context);
    }
}

std::unique_ptr<RealtimeGraphRenderer::PreparedGraph>
RealtimeGraphRenderer::prepareGraph(
        GraphExecutionPlan plan,
        uint64_t revision,
        const AudioExecutionSpec& spec) {
    auto prepared = std::make_unique<PreparedGraph>();
    prepared->revision = revision;
    prepared->plan = std::move(plan);
    prepared->spec = spec;
    // Realtime execution never captures traversal grids.
    prepared->spec.prewarmTraversalGrid = false;
    PreparedKeyEnvelopes::prepare(prepared->plan);
    if (!prepared->plan.oscillatorRegions.empty()) {
        const auto& nodeId = prepared->plan.oscillatorRegions.front().voiceContextNodeId;
        const auto found = std::find_if(
                prepared->plan.voiceContexts.begin(),
                prepared->plan.voiceContexts.end(),
                [&](const CompiledVoiceContext& context) { return context.nodeId == nodeId; });
        if (found != prepared->plan.voiceContexts.end()) {
            prepared->monophonicLegato = found->monophonicLegato;
            prepared->portamentoSeconds = found->portamento ? found->portamentoSeconds : 0.f;
        }
    }
    prepared->pitchRamps.resize((int) (voiceCount * spec.maximumFrameCount));
    for (size_t voiceIndex = 0; voiceIndex < voiceCount; ++voiceIndex) {
        prepared->executor.prepareRealtimeVoiceExecution(
                prepared->plan,
                prepared->spec,
                (int) voiceIndex);
    }
    prepared->executor.prepareRealtimeGlobalExecution(
            prepared->plan,
            prepared->spec);
    prepared->blockStorageValues
            = prepared->executor.preparedBlockStorageValueCount()
                    + (uint64_t) prepared->pitchRamps.size();
    prepared->gridStorageValues
            = prepared->executor.preparedGridStorageValueCount();
    return prepared;
}

float RealtimeGraphRenderer::maximumVoiceDurationSeconds(
        const GraphExecutionPlan& plan) {
    float duration = 0.f;
    for (const auto& context : plan.voiceContexts) {
        duration = jmax(duration, context.voiceDurationSeconds);
    }
    return duration > 0.f ? duration : 1.f;
}

void RealtimeGraphRenderer::setPreparedGraph(PreparedGraph* graph) {
    if (preparedGraph == graph) {
        return;
    }
    resetVoices(graph == nullptr);
    preparedGraph = graph;
    activeRevision.store(graph == nullptr ? 0 : graph->revision, std::memory_order_release);
    activeExecutionStepCount.store(
            graph == nullptr ? 0 : graph->plan.steps.size(),
            std::memory_order_release);
    activeOscillatorRegionCount.store(
            graph == nullptr ? 0 : graph->plan.oscillatorRegions.size(),
            std::memory_order_release);
}

VoicePlaybackFrame RealtimeGraphRenderer::voicePlaybackFrame(double timeSeconds) const {
    VoicePlaybackFrame frame;
    if (preparedGraph == nullptr) {
        return frame;
    }
    const double duration = voiceDurationSecondsFor(preparedGraph->plan,
            voiceDurationOverrideSeconds.load(std::memory_order_acquire));
    for (const auto& voice : voices) {
        if (voice.active) {
            frame.voices[frame.count++] = {
                    voice.startOrder, voice.noteNumber,
                    jmax(0., timeSeconds - voice.startedAtSeconds),
                    voice.released ? jmax(0., timeSeconds - voice.releasedAtSeconds) : 0.,
                    duration, voice.released
            };
        }
    }
    return frame;
}

void RealtimeGraphRenderer::setVoiceDurationSeconds(float durationSeconds) {
    voiceDurationOverrideSeconds.store(
            jmax(durationSeconds, 0.001f),
            std::memory_order_release);
}

uint64_t RealtimeGraphRenderer::process(
        RealtimeMidiEventQueue& events,
        float* const* outputChannels,
        int outputChannelCount,
        int frameCount,
        double sampleRate,
        double callbackStartSeconds,
        AudioPerformanceMetrics::RealtimeSample* performanceSample,
        VoicePlaybackCapture* playback) {
    monitorLeftPeak.store(0.f, std::memory_order_relaxed);
    monitorRightPeak.store(0.f, std::memory_order_relaxed);
    const uint64_t callback = callbackCounter.fetch_add(
            1,
            std::memory_order_relaxed) + 1;
    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::OutputClear);
        for (int channel = 0; channel < outputChannelCount; ++channel) {
            if (outputChannels[channel] != nullptr) {
                Buffer<float>(outputChannels[channel], frameCount).zero();
            }
        }
    }
    if (performanceSample != nullptr) {
        performanceSample->graphRevision = preparedGraph == nullptr
                ? 0
                : preparedGraph->revision;
        performanceSample->executionStepCount = preparedGraph == nullptr
                ? 0
                : (uint32_t) preparedGraph->plan.steps.size();
        performanceSample->blockStorageValues = preparedGraph == nullptr
                ? 0
                : preparedGraph->blockStorageValues;
        performanceSample->gridStorageValues = preparedGraph == nullptr
                ? 0
                : preparedGraph->gridStorageValues;
    }

    if (preparedGraph == nullptr
            || frameCount <= 0
            || (size_t) frameCount > preparedGraph->spec.maximumFrameCount) {
        activeVoices.store(0, std::memory_order_relaxed);
        outputPeak.store(0.f, std::memory_order_relaxed);
        outputRms.store(0.f, std::memory_order_relaxed);
        outputLeftPeak.store(0.f, std::memory_order_relaxed);
        outputRightPeak.store(0.f, std::memory_order_relaxed);
        return callback;
    }

    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::BlockSetup);
        currentSampleRate = sampleRate;
        currentBlockStartSeconds = callbackStartSeconds;
        beginBlock();
    }

    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::MidiScheduling);
        const auto counts = consumeEvents(
                events,
                frameCount,
                sampleRate,
                callbackStartSeconds,
                playback);
        if (performanceSample != nullptr) {
            performanceSample->dequeuedMidiEventCount = counts.dequeuedEvents;
            performanceSample->sortedMidiItemCount = counts.sortedItems;
            performanceSample->compactedMidiItemCount = counts.compactedItems;
        }
    }
    if (performanceSample != nullptr) {
        performanceSample->scheduledMidiEventCount = (uint16_t) scheduledEventCount;
    }

    renderVoices(
            outputChannels,
            outputChannelCount,
            frameCount,
            sampleRate,
            performanceSample);
    capturePlaybackBefore(playback, (size_t) frameCount);

    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::MeterPublication);
        publishMetrics(outputChannels, outputChannelCount, frameCount);
    }
    return callback;
}

void RealtimeGraphRenderer::resetVoices(bool resetControls) {
    cursorExchange.publish({});
    for (auto& voice : voices) {
        voice.context.events.clear();
        voice.context.controlEvents.clear();
        voice.context.noteRetargets.clear();
        voice.context.oscillatorPitchOffsets.nullify();
        voice.notes.reset();
        voice.playbackCursor = {};
        voice.active = false;
        voice.released = false;
        voice.normalizedTime = 0.f;
    }
    scheduledEventCount = 0;
    pendingStolenNoteOffs = {};
    if (resetControls) {
        midiControls.reset();
        pitchBends.fill(0.f);
    }
    activeVoices.store(0, std::memory_order_relaxed);
}

void RealtimeGraphRenderer::beginBlock() {
    midiControls.beginBlock();
    for (auto& voice : voices) {
        voice.context.events.clear();
        voice.context.controlEvents.clear();
        voice.context.noteRetargets.clear();
        voice.blockStartNote = voice.noteNumber;
        voice.pitchRenderedThrough = 0;
        const auto index = (size_t) (&voice - voices.data());
        const int frames = (int) preparedGraph->spec.maximumFrameCount;
        voice.context.oscillatorPitchOffsets = preparedGraph->pitchRamps.section((int) index * frames, frames);
    }
}

RealtimeGraphRenderer::MidiSchedulingOperationCounts
RealtimeGraphRenderer::consumeEvents(
        RealtimeMidiEventQueue& queue,
        int frameCount,
        double sampleRate,
        double callbackStartSeconds,
        VoicePlaybackCapture* playback) {
    MidiSchedulingOperationCounts counts;
    for (size_t index = 0; index < RealtimeMidiEventQueue::sourceCount; ++index) {
        const auto source = (MidiEventSource) index;
        if (queue.consumeRecoveryRequest(source)) {
            releaseSource(source, 0);
        }
    }

    const uint32_t currentPatternGeneration = queue.generation(
            MidiEventSource::PatternPlayback);
    if (currentPatternGeneration != patternPlaybackGeneration) {
        if (preparedGraph->monophonicLegato) {
            releaseSource(MidiEventSource::PatternPlayback, 0);
        }
        size_t retainedCount {};
        for (size_t index = 0; index < scheduledEventCount; ++index) {
            if (queue.isCurrent(scheduledEvents[index])) {
                scheduledEvents[retainedCount++] = scheduledEvents[index];
            }
        }
        scheduledEventCount = retainedCount;
        patternPlaybackGeneration = currentPatternGeneration;
    }

    RealtimeMidiEvent event;
    while (scheduledEventCount < scheduledEvents.size() && queue.dequeue(event)) {
        if (queue.isCurrent(event)) {
            scheduledEvents[scheduledEventCount++] = event;
        }
        ++counts.dequeuedEvents;
    }

    if (counts.dequeuedEvents > 0) {
        counts.sortedItems = (uint16_t) scheduledEventCount;
        std::sort(
                scheduledEvents.begin(),
                scheduledEvents.begin() + scheduledEventCount,
                [](const auto& left, const auto& right) {
                    if (left.timestampSeconds == right.timestampSeconds) {
                        return left.sequence < right.sequence;
                    }
                    return left.timestampSeconds < right.timestampSeconds;
                });
    }

    const double callbackEndSeconds = callbackStartSeconds
            + (double) frameCount / sampleRate;
    size_t consumedCount {};
    while (consumedCount < scheduledEventCount
            && scheduledEvents[consumedCount].timestampSeconds < callbackEndSeconds) {
        const RealtimeMidiEvent& scheduled = scheduledEvents[consumedCount];
        const double relativeSamples = (scheduled.timestampSeconds - callbackStartSeconds) * sampleRate;
        const size_t sampleOffset = (size_t) jlimit(
                0,
                frameCount - 1,
                roundToInt(relativeSamples));
        capturePlaybackBefore(playback, sampleOffset);
        if (queue.isCurrent(scheduled)) {
            applyEvent(scheduled, sampleOffset);
        }
        ++consumedCount;
    }

    if (consumedCount > 0) {
        counts.compactedItems = (uint16_t) (scheduledEventCount - consumedCount);
        std::move(
                scheduledEvents.begin() + consumedCount,
                scheduledEvents.begin() + scheduledEventCount,
                scheduledEvents.begin());
        scheduledEventCount -= consumedCount;
    }
    capturePlaybackBefore(playback, (size_t) frameCount - 1);
    return counts;
}

void RealtimeGraphRenderer::capturePlaybackBefore(VoicePlaybackCapture* playback, size_t sampleOffset) {
    if (playback == nullptr) {
        return;
    }
    while (playback->next < playback->count
            && playback->samples[playback->next] - playback->sampleOrigin < sampleOffset) {
        const auto offset = playback->samples[playback->next] - playback->sampleOrigin;
        playback->frames[playback->next] = voicePlaybackFrame(
                currentBlockStartSeconds + offset / currentSampleRate);
        ++playback->next;
    }
}

void RealtimeGraphRenderer::applyEvent(
        const RealtimeMidiEvent& event,
        size_t sampleOffset) {
    switch (event.kind) {
        case RealtimeMidiEvent::Kind::NoteOn:
            if (preparedGraph->monophonicLegato) {
                const auto found = std::find_if(voices.begin(), voices.end(), [&](const Voice& voice) {
                    return voice.active && !voice.released
                            && voice.source == event.source && voice.midiChannel == event.channel;
                });
                if (found != voices.end()) {
                    renderPitchThrough(*found, sampleOffset);
                    found->notes.press(event.data1, glideSamples());
                    retargetVoice(*found, found->notes.currentNote(), sampleOffset);
                    return;
                }
            }
            allocateVoice(event, sampleOffset);
            return;

        case RealtimeMidiEvent::Kind::NoteOff: {
            if (preparedGraph->monophonicLegato) {
                auto& pending = pendingStolenNoteOffs[(size_t) event.source]
                        [(size_t) event.channel - 1][(size_t) event.data1];
                if (pending > 0) {
                    --pending;
                    return;
                }
                for (auto& voice : voices) {
                    if (!voice.active || voice.released || voice.source != event.source
                            || voice.midiChannel != event.channel) {
                        continue;
                    }
                    renderPitchThrough(voice, sampleOffset);
                    if (!voice.notes.release(event.data1, glideSamples())) {
                        return;
                    }
                    const int current = voice.notes.currentNote();
                    if (current >= 0) {
                        retargetVoice(voice, current, sampleOffset);
                        return;
                    }
                    break;
                }
            }
            Voice* oldestMatchingVoice {};
            for (auto& voice : voices) {
                if (voice.active
                        && !voice.released
                        && voice.source == event.source
                        && voice.midiChannel == event.channel
                        && voice.noteNumber == event.data1) {
                    if (oldestMatchingVoice == nullptr
                            || voice.startOrder < oldestMatchingVoice->startOrder) {
                        oldestMatchingVoice = &voice;
                    }
                }
            }
            if (oldestMatchingVoice != nullptr) {
                const bool hasTail = preparedGraph->executor.hasVoiceTailProcessor(
                        oldestMatchingVoice->context.voiceIndex);
                oldestMatchingVoice->context.events.push_back({
                        hasTail ? NoteLifecycleType::NoteOff : NoteLifecycleType::Reset,
                        sampleOffset,
                        oldestMatchingVoice->context.voiceIndex
                });
                oldestMatchingVoice->releasedAtSeconds = currentBlockStartSeconds + sampleOffset / currentSampleRate;
                oldestMatchingVoice->released = true;
            }
            return;
        }

        case RealtimeMidiEvent::Kind::PitchWheel: {
            for (auto& voice : voices) {
                if (voice.active && voice.midiChannel == event.channel) {
                    renderPitchThrough(voice, sampleOffset);
                }
            }
            const int delta = event.toMidiMessage().getPitchWheelValue() - 8192;
            pitchBends[event.channel - 1] = 2.f * delta / (delta < 0 ? 8192.f : 8191.f);
            return;
        }

        case RealtimeMidiEvent::Kind::Utility:
            midiControls.offsetUtility(event.channel, event.data1, event.data2, sampleOffset);
            return;

        case RealtimeMidiEvent::Kind::Controller:
        case RealtimeMidiEvent::Kind::ChannelPressure:
            midiControls.ingest(event.toMidiMessage(), sampleOffset);
            return;

        case RealtimeMidiEvent::Kind::AllNotesOff:
            releaseSource(event.source, sampleOffset,
                    preparedGraph->monophonicLegato ? event.channel : 0);
            return;

        case RealtimeMidiEvent::Kind::AllSoundOff:
            resetSource(event.source, sampleOffset,
                    preparedGraph->monophonicLegato ? event.channel : 0);
            return;
    }
}

void RealtimeGraphRenderer::releaseSource(
        MidiEventSource source,
        size_t sampleOffset,
        int channel) {
    auto& pending = pendingStolenNoteOffs[(size_t) source];
    for (size_t index = 0; index < pending.size(); ++index) {
        if (channel == 0 || (int) index + 1 == channel) {
            pending[index].fill(0);
        }
    }
    for (auto& voice : voices) {
        if (!voice.active || voice.released || voice.source != source
                || (channel != 0 && voice.midiChannel != channel)) {
            continue;
        }
        const bool hasTail = preparedGraph != nullptr
                && preparedGraph->executor.hasVoiceTailProcessor(voice.context.voiceIndex);
        renderPitchThrough(voice, sampleOffset);
        voice.context.events.push_back({
                hasTail ? NoteLifecycleType::NoteOff : NoteLifecycleType::Reset,
                sampleOffset,
                voice.context.voiceIndex
        });
        voice.releasedAtSeconds = currentBlockStartSeconds + sampleOffset / currentSampleRate;
        voice.released = true;
        voice.notes.reset();
    }
}

void RealtimeGraphRenderer::resetSource(
        MidiEventSource source,
        size_t sampleOffset,
        int channel) {
    auto& pending = pendingStolenNoteOffs[(size_t) source];
    for (size_t index = 0; index < pending.size(); ++index) {
        if (channel == 0 || (int) index + 1 == channel) {
            pending[index].fill(0);
        }
    }
    for (auto& voice : voices) {
        if (!voice.active || voice.source != source
                || (channel != 0 && voice.midiChannel != channel)) {
            continue;
        }
        renderPitchThrough(voice, sampleOffset);
        voice.context.events.push_back({
                NoteLifecycleType::Reset,
                sampleOffset,
                voice.context.voiceIndex
        });
        voice.releasedAtSeconds = currentBlockStartSeconds + sampleOffset / currentSampleRate;
        voice.released = true;
        voice.notes.reset();
    }
}

RealtimeGraphRenderer::Voice& RealtimeGraphRenderer::allocateVoice(
        const RealtimeMidiEvent& event,
        size_t sampleOffset) {
    auto selected = std::find_if(voices.begin(), voices.end(), [](const auto& voice) {
        return !voice.active;
    });
    if (selected == voices.end()) {
        selected = std::min_element(voices.begin(), voices.end(), [](const auto& left, const auto& right) {
            return left.startOrder < right.startOrder;
        });
        if (preparedGraph->monophonicLegato) {
            renderPitchThrough(*selected, sampleOffset);
            selected->notes.abandon(pendingStolenNoteOffs[(size_t) selected->source]
                    [(size_t) selected->midiChannel - 1]);
        }
        selected->context.events.push_back({
                NoteLifecycleType::Reset,
                sampleOffset,
                selected->context.voiceIndex
        });
    }

    const int voiceIndex = (int) std::distance(voices.begin(), selected);
    const bool replacing = selected->active && preparedGraph->monophonicLegato;
    if (replacing && selected->pitchRenderedThrough > 0) {
        selected->context.oscillatorPitchOffsets.section(0, (int) selected->pitchRenderedThrough).add(
                (float) selected->oscillatorNoteNumber - event.data1);
    }
    selected->context.voiceIndex = voiceIndex;
    selected->context.events.push_back({ NoteLifecycleType::NoteOn, sampleOffset, voiceIndex });
    selected->context.lifecycleSeed = event.lifecycleSeed;
    selected->context.hasLifecycleSeed = true;
    selected->context.hasDeterministicRandomSeed = hasDeterministicRandomSeed;
    selected->context.deterministicRandomSeed = deterministicRandomSeed + voiceIndex * 3;
    selected->source = event.source;
    selected->startOrder = ++nextVoiceOrder;
    selected->midiChannel = event.channel;
    selected->noteNumber = event.data1;
    if (replacing) {
        selected->context.noteRetargets.push_back({ sampleOffset,
                jlimit(0, 127, event.data1 + controlNoteOffset) });
    } else {
        selected->blockStartNote = event.data1;
    }
    selected->oscillatorNoteNumber = event.data1;
    if (preparedGraph->monophonicLegato) {
        selected->notes.start(event.data1);
    }
    selected->velocity = (float) event.data2 / 127.f;
    selected->normalizedTime = 0.f;
    selected->startedAtSeconds = currentBlockStartSeconds + sampleOffset / currentSampleRate;
    selected->releasedAtSeconds = 0.;
    selected->playbackCursor = {};
    selected->active = true;
    selected->released = false;
    return *selected;
}

size_t RealtimeGraphRenderer::glideSamples() const {
    return (size_t) std::max(0, roundToInt(preparedGraph->portamentoSeconds * currentSampleRate));
}

void RealtimeGraphRenderer::renderPitchThrough(Voice& voice, size_t sampleOffset) {
    auto values = voice.context.oscillatorPitchOffsets;
    const size_t end = std::min(sampleOffset, (size_t) values.size());
    if (end <= voice.pitchRenderedThrough) {
        return;
    }
    auto section = values.section(
            (int) voice.pitchRenderedThrough,
            (int) (end - voice.pitchRenderedThrough));
    const float bend = pitchBends[voice.midiChannel - 1];
    if (preparedGraph->monophonicLegato) {
        voice.notes.renderPitch(section);
        section.add(bend - (float) voice.oscillatorNoteNumber);
    } else {
        section.set(bend);
    }
    voice.pitchRenderedThrough = end;
}

void RealtimeGraphRenderer::retargetVoice(Voice& voice, int noteNumber, size_t sampleOffset) {
    voice.noteNumber = noteNumber;
    voice.context.noteRetargets.push_back({
            sampleOffset, jlimit(0, 127, noteNumber + controlNoteOffset) });
}

void RealtimeGraphRenderer::renderVoices(
        float* const* outputChannels,
        int outputChannelCount,
        int frameCount,
        double sampleRate,
        AudioPerformanceMetrics::RealtimeSample* performanceSample) {
    PlaybackCursorFrame cursorFrame;
    cursorFrame.nodeKey = cursorExchange.requested();
    cursorFrame.graphRevision = preparedGraph->revision;
    size_t activeCount = 0;
    GraphExecutionOperationCounts operationCounts;
    if (performanceSample != nullptr && performanceSample->nodes.enabled) {
        operationCounts.nodes = &performanceSample->nodes;
    }
    GraphExecutionOperationCounts* measuredOperations = performanceSample == nullptr
            ? nullptr
            : &operationCounts;
    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::VoiceRendering);
        const float durationOverride = voiceDurationOverrideSeconds.load(
                std::memory_order_acquire);
        const float durationSeconds = voiceDurationSecondsFor(
                preparedGraph->plan,
                durationOverride);
        const float inverseDuration = 1.f / durationSeconds;
        const double timeIncrement = sampleRate > 0.
                ? inverseDuration / sampleRate
                : 0.f;
        const double volumeClockSampleRate = volumeEnvelopeClockSampleRate > 0.
                ? volumeEnvelopeClockSampleRate
                : sampleRate;
        const double volumeEnvelopeTimeIncrement = volumeClockSampleRate > 0.
                ? inverseDuration / volumeClockSampleRate
                : 0.f;

        preparedGraph->executor.beginRealtimeVoiceMix(
                preparedGraph->plan,
                (size_t) frameCount);

        for (auto& voice : voices) {
            if (!voice.active) {
                continue;
            }
            voice.context.controls.noteNumber = jlimit(0, 127, voice.blockStartNote + controlNoteOffset);
            voice.context.controls.keyScaleNote = keyScaleNoteOverride;
            voice.context.oscillatorNoteNumber = preparedGraph->monophonicLegato
                    ? voice.oscillatorNoteNumber : voice.noteNumber;
            auto& offsets = voice.context.oscillatorPitchOffsets;
            if (preparedGraph->monophonicLegato || voice.pitchRenderedThrough || pitchBends[voice.midiChannel - 1] != 0.f) {
                renderPitchThrough(voice, (size_t) frameCount);
                offsets = offsets.withSize(frameCount);
            } else {
                offsets.nullify();
            }
            voice.context.controls.velocity = voice.velocity;
            voice.context.controls.normalizedVoiceTime = voice.normalizedTime;
            voice.context.controls.normalizedVoiceTimeIncrement = timeIncrement;
            voice.context.controls.normalizedVolumeEnvelopeTimeIncrement
                    = volumeEnvelopeTimeIncrement;
            voice.context.spectralStageCapture = spectralStageCapture;
            midiControls.populateVoice(voice.context, voice.midiChannel);

            // Oscillator frames can span callbacks; keep the last resolved
            // position while their already-rendered audio is consumed.
            auto& cursor = voice.playbackCursor;
            if (cursor.nodeKey != cursorFrame.nodeKey) {
                cursor = {};
                cursor.nodeKey = cursorFrame.nodeKey;
            }
            voice.context.playbackCursor = cursor.nodeKey != 0 ? &cursor : nullptr;
            preparedGraph->executor.processRealtimeVoiceToMix(
                    preparedGraph->plan,
                    (size_t) frameCount,
                    { sampleRate },
                    voice.context,
                    measuredOperations);

            voice.context.playbackCursor = nullptr;
            cursor.released = voice.released;
            voice.normalizedTime = jmin(
                    1.f,
                    voice.normalizedTime
                            + (float) (timeIncrement * (double) frameCount));
            if (voice.released && !preparedGraph->executor.hasActiveVoiceTail(
                    voice.context.voiceIndex)) {
                voice.active = false;
            }
            if (voice.active) {
                if (cursor.hasMorph || cursor.hasEnvelopeTime) {
                    cursorFrame.voices[cursorFrame.count++] = cursor;
                }
                ++activeCount;
            }
        }
    }
    const auto playback = voicePlaybackFrame(currentBlockStartSeconds + frameCount / sampleRate);
    for (size_t index = 0; index < playback.count; ++index) {
        const auto& voice = playback.voices[index];
        cursorFrame.timeline[cursorFrame.timelineCount++] = {
                (float) (voice.ageSeconds / voice.durationSeconds),
                voice.released ? (float) ((voice.ageSeconds - voice.releaseAgeSeconds) / voice.durationSeconds) : -1.f
        };
    }
    cursorExchange.publish(cursorFrame);
    if (performanceSample != nullptr) {
        performanceSample->activeVoiceCount = (uint16_t) activeCount;
    }

    GraphAudioOutputView output;
    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::GlobalRendering);
        output = preparedGraph->executor.processRealtimeGlobal(
                preparedGraph->plan,
                (size_t) frameCount,
                { sampleRate },
                measuredOperations);
    }

    {
        AudioPerformanceMetrics::ScopedRealtimeStage stage(
                performanceSample,
                AudioPerformanceMetrics::Stage::OutputConditioning);
        if (output.isValid() && output.payload != nullptr && outputChannelCount > 0) {
            const auto& payload = *output.payload;
            if (outputChannels[0] != nullptr) {
                Buffer<float>(const_cast<float*>(payload.block.samples.data()), frameCount)
                        .copyTo(Buffer<float>(outputChannels[0], frameCount));
            }
            if (outputChannelCount > 1 && outputChannels[1] != nullptr) {
                const SignalBuffer& right = payload.isStereo()
                        ? payload.secondaryBlock.samples
                        : payload.block.samples;
                Buffer<float>(const_cast<float*>(right.data()), frameCount)
                        .copyTo(Buffer<float>(outputChannels[1], frameCount));
            }
        }

        for (int channel = 0; channel < jmin(2, outputChannelCount); ++channel) {
            if (outputChannels[channel] != nullptr) {
                Buffer<float>(outputChannels[channel], frameCount).mul(outputGain);
            }
        }
    }
    const auto* monitor = preparedGraph->executor.outputMonitorSignal(preparedGraph->plan);
    const auto peakFor = [frameCount](const SignalBlock& block) {
        if (block.samples.size() < (size_t) frameCount) {
            return 0.f;
        }
        float minimum {};
        float maximum {};
        Buffer<float>(const_cast<float*>(block.samples.data()), frameCount).minmax(minimum, maximum);
        return jmax(-minimum, maximum);
    };
    const float left = monitor != nullptr ? peakFor(monitor->block) : 0.f;
    monitorLeftPeak.store(left, std::memory_order_relaxed);
    monitorRightPeak.store(monitor != nullptr && monitor->isStereo()
            ? peakFor(monitor->secondaryBlock) : left, std::memory_order_relaxed);
    activeVoices.store(activeCount, std::memory_order_relaxed);
    if (performanceSample != nullptr) {
        performanceSample->executionStepVisitCount = operationCounts.stepVisits;
        performanceSample->modulationBindingVisitCount
                = operationCounts.modulationBindingVisits;
        performanceSample->spectralTransferBindingVisitCount
                = operationCounts.spectralTransferBindingVisits;
        performanceSample->contextPatchCount = operationCounts.contextPatches;
        const auto& oscillator = operationCounts.oscillator;
        performanceSample->oscillatorRegionRenderCount
                = oscillator.regionRenderCount;
        performanceSample->oscillatorRecipeRenderCount
                = oscillator.recipeRenderCount;
        performanceSample->oscillatorLaneCycleCount
                = oscillator.laneCycleCount;
        performanceSample->oscillatorMixedLaneCount
                = oscillator.mixedLaneCount;
        performanceSample->oscillatorStageDurations[(size_t)
                AudioPerformanceMetrics::OscillatorStage::RegionRendering]
                = oscillator.regionDurationMicroseconds;
        performanceSample->oscillatorStageDurations[(size_t)
                AudioPerformanceMetrics::OscillatorStage::RecipeRendering]
                = oscillator.recipeDurationMicroseconds;
        performanceSample->oscillatorStageDurations[(size_t)
                AudioPerformanceMetrics::OscillatorStage::LaneRendering]
                = oscillator.laneDurationMicroseconds;
        performanceSample->oscillatorStageDurations[(size_t)
                AudioPerformanceMetrics::OscillatorStage::OutputMixing]
                = oscillator.mixDurationMicroseconds;
        for (size_t index = 0; index < oscillatorRecipeStageCount; ++index) {
            performanceSample->oscillatorRecipeStageDurations[index]
                    = oscillator.recipeStageDurations[index];
            performanceSample->oscillatorRecipeStageOperationCounts[index]
                    = oscillator.recipeStageOperationCounts[index];
        }
        performanceSample->timeSources = oscillator.timeSources;
        performanceSample->spectralSources = oscillator.spectralSources;
    }
}

void RealtimeGraphRenderer::publishMetrics(
        float* const* outputChannels,
        int outputChannelCount,
        int frameCount) {
    float peak {};
    double squaredNorm {};
    int measuredChannels {};
    std::array<float, 2> channelPeaks {};
    std::array<bool, 2> channelMeasured {};
    for (int channel = 0; channel < jmin(2, outputChannelCount); ++channel) {
        if (outputChannels[channel] == nullptr) {
            continue;
        }
        Buffer<float> output(outputChannels[channel], frameCount);
        const float norm = output.normL2();
        if (!std::isfinite(norm)) {
            output.zero();
            continue;
        }
        float minimum {};
        float maximum {};
        output.minmax(minimum, maximum);
        channelPeaks[(size_t) channel] = jmax(-minimum, maximum);
        channelMeasured[(size_t) channel] = true;
        peak = jmax(peak, channelPeaks[(size_t) channel]);
        squaredNorm += (double) norm * (double) norm;
        ++measuredChannels;
    }

    const double denominator = (double) jmax(1, measuredChannels * frameCount);
    const float fallbackPeak = channelMeasured[0] ? channelPeaks[0] : channelPeaks[1];
    const float leftPeak = channelMeasured[0] ? channelPeaks[0] : fallbackPeak;
    const float rightPeak = channelMeasured[1] ? channelPeaks[1] : leftPeak;
    outputPeak.store(peak, std::memory_order_relaxed);
    outputRms.store((float) std::sqrt(squaredNorm / denominator), std::memory_order_relaxed);
    outputLeftPeak.store(leftPeak, std::memory_order_relaxed);
    outputRightPeak.store(rightPeak, std::memory_order_relaxed);
}

}
