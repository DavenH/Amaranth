#pragma once

#include <Array/Buffer.h>

namespace CycleDsp {

struct ReverbKernelConfiguration {
    float roomSize { 0.2f };
    float damping { 0.35f };
    float highPass { 0.05f };
    bool naturalDecay { true };
    bool shapeOnset { true };
};

void buildReverbKernel(
        const ReverbKernelConfiguration& configuration,
        Buffer<float> left,
        Buffer<float> right = {},
        unsigned noiseVariation = 0);

}
