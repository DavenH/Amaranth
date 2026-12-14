#pragma once

#include <memory>
#include <vector>

#include <Algo/FFT.h>
#include <Array/StereoBuffer.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>

namespace CycleV2 {

class SpectralFrameTransformStage final {
public:
    static bool supportsFrameSize(int frameSize);
    bool prepare(int maximumFrameSize);
    Transform* transformFor(int frameSize);

    void forward(
            Transform& transform,
            const StereoBuffer& timeFrame,
            StereoBuffer magnitude,
            StereoBuffer phase,
            int activeHarmonicCount,
            const CycleDsp::SpectralFrameCapture& capture,
            bool held = false) const;
    static bool identicalSpectrum(
            const StereoBuffer& magnitude,
            const StereoBuffer& phase,
            int bins);
    void inverse(
            Transform& transform,
            Buffer<float> magnitude,
            Buffer<float> phase,
            Buffer<float> output,
            int activeHarmonicCount,
            bool clearInactiveBins,
            const CycleDsp::SpectralFrameCapture& capture,
            int channel,
            Buffer<float> identicalFrame = {}) const;

private:
    std::vector<std::unique_ptr<Transform>> transforms;
};

}
