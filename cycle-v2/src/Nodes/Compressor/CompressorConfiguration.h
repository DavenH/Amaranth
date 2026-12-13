#pragma once

#include "Runtime/NodeDspConfiguration.h"

namespace CycleV2 {

struct CompressorConfiguration final : public INodeDspConfiguration {
    explicit CompressorConfiguration(const std::vector<NodeParameter>& parameters);

    AudioModuleRole role() const override { return AudioModuleRole::Compressor; }
    bool isEnabled() const override { return enabled; }

    bool enabled { true };
    float threshold { -18.f };
    float ratio { 4.f };
    float attack { 10.f };
    float release { 150.f };
    float makeup {};
};

}
