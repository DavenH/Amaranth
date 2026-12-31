#pragma once

#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Nodes/Trimesh/Dsp/TrimeshVoiceRasterizer.h"
#include "Runtime/ChainedOscillatorRegionRuntime.h"

#include <memory>

namespace CycleV2 {

class TrimeshOscillatorCycleRenderer final : public OscillatorCycleRenderer {
public:
    bool prepare(
            std::shared_ptr<const TrimeshConfiguration> configurationToUse,
            int laneCount);
    void reset() override;
    void setVoiceLifecycleSeed(uint32_t seed);
    void renderCycleAtMorph(
            const ChainedCycleRenderRequest& request,
            const MorphPosition& morph,
            int noiseSeed,
            Buffer<float> left,
            Buffer<float> right);
    void renderCycle(
            const ChainedCycleRenderRequest& request,
            Buffer<float> left,
            Buffer<float> right) override;

private:
    int preparedLaneCount {};
    std::unique_ptr<TrimeshVoiceRasterizer[]> lanes;
    std::shared_ptr<const TrimeshConfiguration> configuration;
};

}
