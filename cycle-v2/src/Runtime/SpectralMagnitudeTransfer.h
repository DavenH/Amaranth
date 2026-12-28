#pragma once

#include <Array/Buffer.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>

#include <vector>

namespace CycleV2 {

struct GraphExecutionPlan;

enum class SpectralMagnitudeTransferMode {
    None,
    Spectrum,
    Filter
};

struct CompiledSpectralMagnitudeTransfer {
    int sourceBufferIndex { -1 };
    int sourceStepIndex { -1 };
    int sourceOutputIndex { -1 };
    std::vector<int> panStepIndices;

    bool isActive() const {
        return sourceBufferIndex >= 0 && sourceStepIndex >= 0;
    }
};

struct SpectralMagnitudeTransfer {
    SpectralMagnitudeTransferMode mode { SpectralMagnitudeTransferMode::None };
    float range { 0.5f };
    float leftPan { 1.f };
    float rightPan { 1.f };
    bool enabled { true };
    bool bipolar {};

    bool isActive() const { return mode != SpectralMagnitudeTransferMode::None; }
    bool isSpectrum() const { return mode == SpectralMagnitudeTransferMode::Spectrum; }

    void shape(Buffer<float> values, int harmonicCount) const {
        if (!enabled) {
            values.set(isSpectrum() ? 0.f : 1.f);
            return;
        }
        CycleDsp::SpectralLayerCore::shapeMagnitudeOperand(
                values, range, isSpectrum(), bipolar, harmonicCount);
    }

    void applyPan(Buffer<float> values, size_t channel) const {
        if (!enabled) {
            return;
        }
        const float pan = channel == 0 ? leftPan : rightPan;
        if (isSpectrum()) {
            values.mul(pan);
        } else {
            CycleDsp::SpectralLayerCore::applyMultiplicativePan(values, pan);
        }
    }
};

inline void applySpectralMagnitudeTransfer(
        Buffer<float> values,
        const SpectralMagnitudeTransfer& transfer,
        size_t channel,
        int harmonicCount) {
    if (transfer.isActive()) {
        transfer.shape(values, harmonicCount);
        transfer.applyPan(values, channel);
    }
}

SpectralMagnitudeTransfer resolveSpectralMagnitudeTransfer(
        const GraphExecutionPlan& plan,
        const CompiledSpectralMagnitudeTransfer& compiled);

}
