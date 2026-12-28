#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Rasterization/Rasterizer/GraphicRasterizer.h>
#include <UI/VisualDsp.h>

#include "GraphicPlaybackPreparation.h"

namespace Cycle::Rasterization {
namespace {
    std::array<GraphicRasterizer*, 3> rasterizers(SingletonRepo& repo) {
        return { &repo.get<TimeRasterizer>("TimeRasterizer"),
                 &repo.get<SpectRasterizer>("SpectRasterizer"),
                 &repo.get<PhaseRasterizer>("PhaseRasterizer") };
    }
}

GraphicPlaybackPreparation::Captured GraphicPlaybackPreparation::capture(SingletonRepo& repo, bool scratchInputsPending) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const auto roles = rasterizers(repo);
    Captured result;
    result.scratchInputsPending = scratchInputsPending;
    for (std::size_t index = 0; index < roles.size(); ++index) {
        result.contexts[index] = roles[index]->captureMorphContext();
    }
    return result;
}

void GraphicPlaybackPreparation::applySeeds(SingletonRepo& repo, const Captured& captured) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const auto roles = rasterizers(repo);
    for (std::size_t index = 0; index < roles.size(); ++index) {
        auto context = captured.contexts[index];
        if (captured.scratchInputsPending) {
            roles[index]->refreshScratchPosition(context);
        }
        apply(*roles[index], static_cast<Domain>(index), context);
    }
}

void GraphicPlaybackPreparation::pullAndSeed(GraphicRasterizer& rasterizer, Domain domain) {
    apply(rasterizer, domain, rasterizer.captureMorphContext());
}

void GraphicPlaybackPreparation::apply(GraphicRasterizer& rasterizer, Domain domain,
        const GraphicMorphPositionPolicy::Context& context) {
    // Original PlaybackPanel Time, magnitude and phase seed scales, in domain order.
    constexpr int seedScales[] { 12541, 33947, 94121 };
    rasterizer.setMorphPosition(GraphicMorphPositionPolicy().resolve(context));
    rasterizer.setNoiseSeed(int(rasterizer.getMorphPosition().time.getTargetValue()
            * seedScales[static_cast<int>(domain)]));
}

void GraphicPlaybackPreparation::update(GraphicRasterizer& rasterizer, Domain domain) {
    pullAndSeed(rasterizer, domain);
    rasterizer.performUpdate(Update);
}

}
