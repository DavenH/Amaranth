#pragma once

#include <Array/StereoBuffer.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>

#include "Runtime/BinarySignalMath.h"

namespace CycleV2 {

struct SpectralFrameOperand {
    StereoBuffer values;
    const SpectralMagnitudeTransfer* transfer {};

    bool hasTransfer() const { return transfer != nullptr && transfer->isActive(); }
};

class SpectralFrameGraphCombiner final {
public:
    SpectralFrameGraphCombiner(
            const CycleDsp::SpectralFrameCapture& capture,
            int activeHarmonicCount);

    static void applyPan(
            PortDomain domain,
            Buffer<float> source,
            Buffer<float> secondarySource,
            Buffer<float> left,
            Buffer<float> right,
            float pan,
            bool multiplicative);
    void combine(
            BinarySignalOperation operation,
            const SpectralFrameOperand& first,
            const SpectralFrameOperand& second,
            StereoBuffer output,
            StereoBuffer scratch,
            PortDomain outputDomain) const;

private:
    void copyOperand(StereoBuffer output, const SpectralFrameOperand& operand) const;

    const CycleDsp::SpectralFrameCapture& capture;
    int activeHarmonicCount;
};

}
