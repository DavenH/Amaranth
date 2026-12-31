#include <algorithm>
#include <Curve/GuideCurveProvider.h>

#include "Runtime/PreparedCycleEnvelopeBank.h"
#include "Nodes/Envelope/CycleEnvelopePlaybackSource.h"
#include "Runtime/NodeAudioProcessor.h"

namespace CycleV2 {

namespace {

int spectralLaneCount(const CycleEnvelopePlaybackSource& source, int laneCount) {
    const auto* configuration = source.cycleEnvelopeConfiguration();
    return configuration != nullptr && !configuration->randomizedCycleGuide ? 1 : laneCount;
}

}

bool PreparedCycleEnvelopeBank::prepare(
        const GraphExecutionPlan& plan,
        const OscillatorRegionPlan& region,
        const std::vector<NodeAudioProcessor*>& processors,
        int laneCount,
        const String& pitchEnvelopeNodeId) {
    entries.clear();
    pitchEntryIndex = -1;
    if (laneCount < 1) {
        return false;
    }

    for (const int stepIndex : region.stepIndices) {
        if (stepIndex < 0 || stepIndex >= (int) plan.steps.size()) {
            return false;
        }
        for (const auto& attachment : plan.steps[(size_t) stepIndex].attachments) {
            if (attachment.destPortId != "scratch"
                    || contains(attachment.sourceBufferIndex)
                    || attachment.sourceBufferIndex < 0
                    || attachment.sourceBufferIndex >= (int) plan.buffers.size()) {
                continue;
            }
            const int sourceStep = plan.buffers[(size_t) attachment.sourceBufferIndex]
                    .firstProducerStep;
            if (sourceStep < 0 || sourceStep >= (int) processors.size()
                    || processors[(size_t) sourceStep] == nullptr) {
                continue;
            }
            const auto* source = processors[(size_t) sourceStep]
                    ->cycleEnvelopePlaybackSource();
            if (source == nullptr) {
                continue;
            }

            auto& entry = addEntry(*source, plan.steps[(size_t) sourceStep].nodeId,
                    laneCount, region.strategy);
            entry.bufferIndex = attachment.sourceBufferIndex;
        }
    }
    if (pitchEnvelopeNodeId.isNotEmpty()) {
        const auto found = plan.dependencyIndex.stepIndexById.find(
                pitchEnvelopeNodeId);
        if (found == plan.dependencyIndex.stepIndexById.end()
                || found->second < 0
                || found->second >= (int) processors.size()
                || processors[(size_t) found->second] == nullptr) {
            return false;
        }
        const auto* source = processors[(size_t) found->second]
                ->cycleEnvelopePlaybackSource();
        if (source == nullptr) {
            return false;
        }
        pitchEntryIndex = (int) entries.size();
        addEntry(*source, pitchEnvelopeNodeId, laneCount, region.strategy).pitch = true;
    }
    reset();
    return true;
}

PreparedCycleEnvelopeBank::Entry& PreparedCycleEnvelopeBank::addEntry(
        const CycleEnvelopePlaybackSource& source,
        const String& nodeId,
        int laneCount,
        OscillatorExecutionStrategy strategy) {
    auto& entry = *entries.emplace_back(std::make_unique<Entry>());
    entry.nodeKey = (uint64_t) nodeId.hashCode64();
    entry.source = &source;
    // Chained lanes advance on independent clocks even with identical guides.
    entry.laneCount = strategy == OscillatorExecutionStrategy::SharedSpectralFrame
            ? spectralLaneCount(source, laneCount) : laneCount;
    entry.values.resize((size_t) entry.laneCount);
    entry.active.resize((size_t) entry.laneCount);
    entry.noiseOffsets.resize((size_t) entry.laneCount);
    entry.playback.ensureVoiceCount(entry.laneCount);
    entry.playback.setOneSamplePerCycle(true);
    return entry;
}

void PreparedCycleEnvelopeBank::reset() {
    for (auto& ownedEntry : entries) {
        Entry& entry = *ownedEntry;
        entry.playback.noteOn();
        entry.adoptedConfiguration = nullptr;
        entry.adoptedGeneration = 0;
        entry.adoptedLoop = {};
        std::fill(
                entry.values.begin(),
                entry.values.end(),
                entry.pitch ? 0.5f : 0.f);
        std::fill(entry.active.begin(), entry.active.end(), false);
    }
}

void PreparedCycleEnvelopeBank::setVoiceLifecycleSeed(int64_t seed) {
    juce::Random random(seed);
    for (auto& entry : entries) {
        const uint32_t entrySeed = (uint32_t) random.nextInt();
        entry->playback.deriveVoiceOffsets(
                GuideCurveProvider::tableSize,
                Rasterization::GuideCurveSeed::voiceLifecycle(entrySeed));
        // Keep the first lane and subsequent envelopes on their original sequences.
        juce::Random noise(entrySeed);
        for (int lane = 1; lane < entry->laneCount; ++lane) {
            entry->noiseOffsets[(size_t) lane] = noise.nextInt(GuideCurveProvider::tableSize);
        }
    }
}

void PreparedCycleEnvelopeBank::applyLifecycleEvent(
        const NoteLifecycleEvent& event) {
    for (auto& ownedEntry : entries) {
        Entry& entry = *ownedEntry;
        const EnvelopeConfiguration* configuration = adopt(entry);
        if (configuration == nullptr) {
            continue;
        }
        if (event.type == NoteLifecycleType::NoteOn) {
            entry.playback.noteOn();
            std::fill(entry.active.begin(), entry.active.end(), true);
        } else if (event.type == NoteLifecycleType::NoteOff) {
            entry.playback.noteOff(entry.source->cycleEnvelopePlaybackView());
        } else {
            entry.playback.noteOn();
            std::fill(entry.active.begin(), entry.active.end(), false);
        }
    }
}

void PreparedCycleEnvelopeBank::advanceLane(
        int laneIndex,
        int sampleCount,
        double normalizedTimeIncrement,
        PlaybackCursorCapture* cursor) {
    for (auto& entry : entries) {
        advance(*entry, laneIndex, sampleCount, normalizedTimeIncrement, cursor);
    }
}

void PreparedCycleEnvelopeBank::advanceAll(
        int sampleCount,
        double normalizedTimeIncrement,
        PlaybackCursorCapture* cursor) {
    for (auto& ownedEntry : entries) {
        Entry& entry = *ownedEntry;
        for (int laneIndex = 0; laneIndex < entry.laneCount; ++laneIndex) {
            advance(entry, laneIndex, sampleCount, normalizedTimeIncrement, cursor);
        }
    }
}

bool PreparedCycleEnvelopeBank::contains(int bufferIndex) const {
    return entryFor(bufferIndex) != nullptr;
}

bool PreparedCycleEnvelopeBank::matchesSpectralLayout(int laneCount) const {
    return std::all_of(entries.begin(), entries.end(), [laneCount](const auto& entry) {
        return entry->laneCount == spectralLaneCount(*entry->source, laneCount);
    });
}

bool PreparedCycleEnvelopeBank::hasLaneVariation(int bufferIndex) const {
    const auto* entry = entryFor(bufferIndex);
    return entry != nullptr && entry->laneCount > 1;
}

float PreparedCycleEnvelopeBank::value(int bufferIndex, int laneIndex) const {
    const Entry* entry = entryFor(bufferIndex);
    if (entry == nullptr || entry->values.empty()) {
        return 0.f;
    }
    const int index = laneIndex >= 0
            ? std::min(laneIndex, entry->laneCount - 1)
            : entry->laneCount - 1;
    return entry->values[(size_t) index];
}

bool PreparedCycleEnvelopeBank::hasPitchEnvelope() const {
    return pitchEntryIndex >= 0;
}

float PreparedCycleEnvelopeBank::pitchValue(int laneIndex) const {
    if (pitchEntryIndex < 0 || pitchEntryIndex >= (int) entries.size()) {
        return 0.5f;
    }
    const Entry& entry = *entries[(size_t) pitchEntryIndex];
    if (entry.values.empty()) {
        return 0.5f;
    }
    const int index = std::max(0, std::min(laneIndex, entry.laneCount - 1));
    return entry.values[(size_t) index];
}

const EnvelopeConfiguration* PreparedCycleEnvelopeBank::adopt(Entry& entry) {
    const EnvelopeConfiguration* configuration = entry.source == nullptr
            ? nullptr
            : entry.source->cycleEnvelopeConfiguration();
    const uint64_t generation = entry.source == nullptr
            ? 0 : entry.source->cycleEnvelopeGeneration();
    if (configuration != nullptr
            && (configuration != entry.adoptedConfiguration
                    || generation != entry.adoptedGeneration)) {
        const auto replacement = entry.source->cycleEnvelopePlaybackView();
        if (configuration == entry.adoptedConfiguration) {
            entry.playback.adopt(entry.adoptedLoop, replacement);
        } else {
            entry.playback.validate(replacement);
        }
        entry.props.logarithmic = configuration->logarithmic;
        entry.adoptedConfiguration = configuration;
        entry.adoptedGeneration = generation;
        entry.adoptedLoop = Rasterization::EnvelopePlaybackEngine::loopSpan(replacement);
    }
    return configuration;
}

void PreparedCycleEnvelopeBank::advance(
        Entry& entry,
        int laneIndex,
        int sampleCount,
        double normalizedTimeIncrement,
        PlaybackCursorCapture* cursor) {
    if (laneIndex < 0 || laneIndex >= entry.laneCount
            || sampleCount <= 0 || normalizedTimeIncrement <= 0.) {
        return;
    }
    const EnvelopeConfiguration* configuration = adopt(entry);
    if (configuration == nullptr) {
        return;
    }
    if (!configuration->enabled) {
        entry.values[(size_t) laneIndex] = configuration->neutralValue;
        return;
    }
    if (!entry.active[(size_t) laneIndex]) {
        return;
    }

    const int voiceIndex = Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex
            + laneIndex;
    auto view = entry.source->cycleEnvelopePlaybackView();
    view.noiseSeed += entry.noiseOffsets[(size_t) laneIndex];
    entry.active[(size_t) laneIndex] = entry.playback.renderToBuffer(
            view,
            sampleCount,
            normalizedTimeIncrement,
            voiceIndex,
            entry.props,
            1.f);
    entry.values[(size_t) laneIndex] = entry.playback.sustainLevel(voiceIndex);
    if (cursor != nullptr && cursor->nodeKey == entry.nodeKey) {
        cursor->envelopeTime = (float) entry.playback.samplePosition(voiceIndex);
        cursor->hasEnvelopeTime = entry.active[(size_t) laneIndex];
    }
}

PreparedCycleEnvelopeBank::Entry* PreparedCycleEnvelopeBank::entryFor(
        int bufferIndex) {
    if (bufferIndex < 0) {
        return nullptr;
    }
    const auto found = std::find_if(
            entries.begin(), entries.end(), [&](const auto& entry) {
                return entry->bufferIndex == bufferIndex;
            });
    return found == entries.end() ? nullptr : found->get();
}

const PreparedCycleEnvelopeBank::Entry* PreparedCycleEnvelopeBank::entryFor(
        int bufferIndex) const {
    if (bufferIndex < 0) {
        return nullptr;
    }
    const auto found = std::find_if(
            entries.begin(), entries.end(), [&](const auto& entry) {
                return entry->bufferIndex == bufferIndex;
            });
    return found == entries.end() ? nullptr : found->get();
}

}
