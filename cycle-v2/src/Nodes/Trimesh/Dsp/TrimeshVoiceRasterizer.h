#pragma once

#include <Curve/Rasterization/Rasterizer/VoiceRasterizer.h>

namespace CycleV2 {

struct TrimeshConfiguration;

struct TrimeshVoiceRasterizer {
    void prepare(const TrimeshConfiguration& configuration);
    void reset();
    void setVoiceLifecycleSeed(uint32_t seed, int laneIndex);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
};

}
