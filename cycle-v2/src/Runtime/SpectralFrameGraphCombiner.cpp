#include "Runtime/SpectralFrameGraphCombiner.h"

#include "Graph/NodeGraph.h"

#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Util/Arithmetic.h>

namespace CycleV2 {

SpectralFrameGraphCombiner::SpectralFrameGraphCombiner(
        const CycleDsp::SpectralFrameCapture& captureToUse,
        int activeHarmonicCountToUse) :
        capture             (captureToUse)
    ,   activeHarmonicCount (activeHarmonicCountToUse) {
}

void SpectralFrameGraphCombiner::applyPan(
        PortDomain domain,
        Buffer<float> source,
        Buffer<float> secondarySource,
        Buffer<float> left,
        Buffer<float> right,
        float pan,
        bool multiplicative) {
    float leftPan {};
    float rightPan {};
    Arithmetic::getPans(pan, leftPan, rightPan);
    source.copyTo(left);
    secondarySource.copyTo(right);
    if (domain == PortDomain::SpectralMagnitudeSignal && multiplicative) {
        CycleDsp::SpectralLayerCore::applyMultiplicativePan(left, leftPan);
        CycleDsp::SpectralLayerCore::applyMultiplicativePan(right, rightPan);
    } else {
        left.mul(leftPan);
        right.mul(rightPan);
    }
}

void SpectralFrameGraphCombiner::combine(
        BinarySignalOperation operation,
        const SpectralFrameOperand& first,
        const SpectralFrameOperand& second,
        StereoBuffer output,
        StereoBuffer scratch,
        PortDomain outputDomain) const {
    if (first.values.isEmpty()) {
        output.clear();
    } else {
        copyOperand(output, first);
    }
    if (second.hasTransfer()) {
        copyOperand(scratch, second);
    }
    const auto& values = second.hasTransfer() ? scratch : second.values;
    for (int channel = 0; channel < 2; ++channel) {
        const auto captureOperand = [&](Buffer<float> bins) {
            capture.capture(
                    CycleDsp::SpectralStage::MagnitudeOperand,
                    channel,
                    bins.section(1, activeHarmonicCount));
        };
        if (first.hasTransfer()) {
            captureOperand(output[channel]);
        }
        if (second.hasTransfer()) {
            captureOperand(values[channel]);
        }
        if (!values.isEmpty()) {
            BinarySignalMath::combine(output[channel], values[channel], operation);
        }
        BinarySignalMath::clampOutputDomain(output[channel], outputDomain);
    }
}

void SpectralFrameGraphCombiner::copyOperand(
        StereoBuffer output,
        const SpectralFrameOperand& operand) const {
    operand.values.left.copyTo(output.left);
    if (!operand.hasTransfer()) {
        operand.values.right.copyTo(output.right);
        return;
    }

    jassert(operand.values.numChannels == 1);
    operand.transfer->shape(output.left, activeHarmonicCount);
    output.left.copyTo(output.right);
    operand.transfer->applyPan(output.left, 0);
    operand.transfer->applyPan(output.right, 1);
}

}
