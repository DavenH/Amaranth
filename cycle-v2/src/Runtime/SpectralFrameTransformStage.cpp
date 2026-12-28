#include "Runtime/SpectralFrameTransformStage.h"

#include <cstring>

#include <Audio/CycleDsp/SpectralLayerCore.h>

namespace CycleV2 {

namespace {

bool isPowerOfTwo(int value) {
    return value > 1 && (value & (value - 1)) == 0;
}

}

bool SpectralFrameTransformStage::supportsFrameSize(int frameSize) {
    return isPowerOfTwo(frameSize);
}

bool SpectralFrameTransformStage::prepare(int maximumFrameSize) {
    if (!supportsFrameSize(maximumFrameSize)) {
        return false;
    }

    // An earlier region may still need any size already prepared.
    const size_t nextSize = size_t { 2 } << transforms.size();
    for (size_t frameSize = nextSize; frameSize <= (size_t) maximumFrameSize; frameSize *= 2) {
        auto transform = std::make_unique<Transform>();
        transform->allocate((int) frameSize, Transform::DivFwdByN, true);
        transform->setRemovesOffset(true);
        transform->setExclusiveRealtimeAccess(true);
        transforms.push_back(std::move(transform));
    }
    return true;
}

Transform* SpectralFrameTransformStage::transformFor(int frameSize) {
    if (!isPowerOfTwo(frameSize)) {
        return nullptr;
    }
    int index = 0;
    for (int size = 2; size < frameSize; size *= 2) {
        ++index;
    }
    return index < (int) transforms.size()
            ? transforms[(size_t) index].get()
            : nullptr;
}

void SpectralFrameTransformStage::forward(
        Transform& transform,
        const StereoBuffer& timeFrame,
        StereoBuffer magnitude,
        StereoBuffer phase,
        int activeHarmonicCount,
        const CycleDsp::SpectralFrameCapture& capture,
        bool held) const {
    const bool mono = !held && std::memcmp(
            timeFrame.left.get(), timeFrame.right.get(), timeFrame.size() * sizeof(float)) == 0;
    for (int channel = 0; channel < 2; ++channel) {
        capture.capture(CycleDsp::SpectralStage::TimeFrame, channel, timeFrame[channel]);
        // Held frames keep both polar output slots from the last render.
        if (!held) {
            if (channel == 0 || !mono) {
                transform.forward(timeFrame[channel]);
            }
            transform.copyFullPolarSpectrumTo(magnitude[channel], phase[channel]);
        }
        capture.capture(
                CycleDsp::SpectralStage::ForwardFft,
                channel,
                magnitude[channel].section(1, activeHarmonicCount),
                phase[channel].section(1, activeHarmonicCount));
    }
}

bool SpectralFrameTransformStage::identicalSpectrum(
        const StereoBuffer& magnitude,
        const StereoBuffer& phase,
        int bins) {
    const auto identical = [bins](const StereoBuffer& values) {
        jassert(values.size() >= bins);
        return std::memcmp(values.left.get(), values.right.get(), (size_t) bins * sizeof(float)) == 0;
    };
    return identical(magnitude) && (phase.left.empty() || identical(phase));
}

void SpectralFrameTransformStage::inverse(
        Transform& transform,
        Buffer<float> magnitude,
        Buffer<float> phase,
        Buffer<float> output,
        int activeHarmonicCount,
        bool clearInactiveBins,
        const CycleDsp::SpectralFrameCapture& capture,
        int channel,
        Buffer<float> identicalFrame) const {
    capture.capture(
            CycleDsp::SpectralStage::PostLayerSpectrum,
            channel,
            magnitude.section(1, activeHarmonicCount),
            phase.section(1, activeHarmonicCount));
    if (identicalFrame.empty()) {
        if (clearInactiveBins) {
            CycleDsp::SpectralLayerCore::clearBinsAbove(
                    magnitude,
                    phase,
                    activeHarmonicCount + 1);
        }
        transform.setFullPolarSpectrum(magnitude, phase);
        transform.inverse(output);
    } else {
        identicalFrame.copyTo(output);
    }
    capture.capture(
            CycleDsp::SpectralStage::ReconstructedFrame,
            channel,
            output);
}

}
