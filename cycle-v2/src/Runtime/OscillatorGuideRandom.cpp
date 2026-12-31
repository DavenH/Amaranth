#include "Runtime/OscillatorGuideRandom.h"

#include "Graph/GraphCompiler.h"
#include "Nodes/Guide/GuideCurveSnapshotProvider.h"
#include "Runtime/PreparedCycleEnvelopeBank.h"
#include "Runtime/PreparedOscillatorRegion.h"

namespace CycleV2 {

std::optional<OscillatorGuideRandom::Offsets> OscillatorGuideRandom::prepare(
        const PreparedOscillatorProcessContext* context,
        OscillatorExecutionStrategy strategy,
        PreparedCycleEnvelopeBank& envelopes) {
    const auto* voice = context != nullptr ? context->voice : nullptr;
    const bool replay = voice != nullptr && voice->hasDeterministicRandomSeed;
    int64_t seed = GuideCurveSnapshotProvider::visualizationSeed(PortDomain::TimeSignal);
    if (replay) {
        seed = voice->deterministicRandomSeed;
    } else if (voice != nullptr && voice->hasLifecycleSeed) {
        seed = voice->lifecycleSeed;
    }
    if (initialized && noteSeed == seed && deterministic == replay) {
        return std::nullopt;
    }

    initialized = true;
    noteSeed = seed;
    deterministic = replay;
    envelopes.setVoiceLifecycleSeed(seed);
    if (!replay) {
        sourceNoise.setSeed(seed);
        return Offsets { (uint32_t) seed, (uint32_t) seed, (uint32_t) seed };
    }

    // Preserve the Cycle 1 replay streams. Only the time offset consumes a
    // draw from the stream that subsequently supplies oscillator noise.
    const int stream = strategy == OscillatorExecutionStrategy::SharedSpectralFrame ? 1 : 2;
    sourceNoise.setSeed((int64_t) (uint64_t(seed) + stream));
    const auto time = (uint32_t) sourceNoise.nextInt();
    auto spectralOffsets = sourceNoise;
    return Offsets { time, (uint32_t) spectralOffsets.nextInt(), (uint32_t) spectralOffsets.nextInt() };
}

}
