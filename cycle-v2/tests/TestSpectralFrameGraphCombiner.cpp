#include <array>

#include <catch2/catch_test_macros.hpp>

#include "Graph/NodeGraph.h"
#include "Runtime/SpectralFrameGraphCombiner.h"

using namespace CycleV2;

namespace {
    constexpr int valueCount = 5;
    constexpr int activeHarmonicCount = valueCount - 1;
    using Bins = std::array<float, valueCount>;

    StereoBuffer stereo(Bins& left, Bins& right) {
        return { { left.data(), valueCount }, { right.data(), valueCount } };
    }
}

TEST_CASE("Spectral frame combiner preserves stereo inputs and disabled operands",
        "[cycle-v2][runtime][spectral-frame][combiner]") {
    CycleDsp::SpectralStageCaptureRecorder recorder;
    REQUIRE(recorder.prepare(valueCount, 0));
    const CycleDsp::SpectralFrameCapture capture(&recorder, 0, 0, 48);
    const SpectralFrameGraphCombiner combiner(capture, activeHarmonicCount);

    Bins left { 0.f, 0.1f, 0.2f, 0.3f, 0.4f };
    Bins right { 0.f, 0.2f, -0.4f, 0.6f, 0.8f };
    Bins outputLeft {}, outputRight {}, scratchLeft {}, scratchRight {};
    const auto output = stereo(outputLeft, outputRight);
    const auto scratch = stereo(scratchLeft, scratchRight);
    const SpectralFrameOperand input { stereo(left, right) };
    combiner.combine(BinarySignalOperation::Add, {}, input, output, {}, PortDomain::SpectralMagnitudeSignal);
    REQUIRE(outputLeft == left);
    REQUIRE(outputRight == Bins { 0.f, 0.2f, 0.f, 0.6f, 0.8f });

    SpectralMagnitudeTransfer disabled;
    disabled.mode = SpectralMagnitudeTransferMode::Filter;
    disabled.enabled = false;
    combiner.combine(
            BinarySignalOperation::Multiply,
            input,
            { StereoBuffer(input.values.left), &disabled },
            output,
            scratch,
            PortDomain::SpectralMagnitudeSignal);
    REQUIRE(outputLeft == left);
    REQUIRE(outputRight == Bins { 0.f, 0.2f, 0.f, 0.6f, 0.8f });
    for (int channel = 0; channel < 2; ++channel) {
        const auto* captured = recorder.record(CycleDsp::SpectralStage::MagnitudeOperand, channel);
        REQUIRE(captured != nullptr);
        REQUIRE(captured->primary.size() == activeHarmonicCount);
        REQUIRE(captured->primary[0] == 1.f);
    }
}

TEST_CASE("Shared magnitude shaping matches independent channel transfers and captures",
        "[cycle-v2][runtime][spectral-frame][combiner]") {
    using Mode = SpectralMagnitudeTransferMode;
    Bins source { 0.f, 0.25f, -0.1f, 0.6f, 0.8f };
    const auto original = source;
    const StereoBuffer mono(Buffer<float>(source.data(), valueCount));
    Bins left {}, right {}, scratchLeft {}, scratchRight {};
    const auto output = stereo(left, right);

    for (const auto& [mode, bipolar] : { std::pair { Mode::Spectrum, false }, { Mode::Spectrum, true },
                                        { Mode::Filter, false }, { Mode::Filter, true } }) {
        SpectralMagnitudeTransfer a { mode, 0.25f, 1.f, 0.2f, true, bipolar };
        SpectralMagnitudeTransfer b { mode, 0.5f, 0.4f, 1.f, true, bipolar };
        const auto operation = a.isSpectrum() ? BinarySignalOperation::Add : BinarySignalOperation::Multiply;
        for (int occurrence : { 0, 1 }) {
            CycleDsp::SpectralStageCaptureRecorder recorder;
            REQUIRE(recorder.prepare(valueCount, 0, occurrence));
            const CycleDsp::SpectralFrameCapture capture(&recorder, 0, 0, 48);
            SpectralFrameGraphCombiner(capture, activeHarmonicCount).combine(
                    operation,
                    { mono, &a },
                    { mono, &b },
                    output,
                    stereo(scratchLeft, scratchRight),
                    PortDomain::SpectralMagnitudeSignal);
            REQUIRE(source == original);
            for (int channel = 0; channel < 2; ++channel) {
                Bins first = source;
                Bins second = source;
                applySpectralMagnitudeTransfer({ first.data(), valueCount }, a, channel, activeHarmonicCount);
                applySpectralMagnitudeTransfer({ second.data(), valueCount }, b, channel, activeHarmonicCount);
                const auto* captured = recorder.record(CycleDsp::SpectralStage::MagnitudeOperand, channel);
                REQUIRE(captured != nullptr);
                for (int i = 0; i < valueCount; ++i) {
                    const float expected = a.isSpectrum() ? first[i] + second[i] : first[i] * second[i];
                    REQUIRE(output[channel][i] == jmax(0.f, expected));
                    if (i > 0) {
                        REQUIRE(captured->primary[i - 1] == (occurrence == 0 ? first[i] : second[i]));
                    }
                }
            }
        }
    }
}
