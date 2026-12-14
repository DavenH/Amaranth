#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <cmath>
#include <vector>

#include "Runtime/SpectralFrameTransformStage.h"

using namespace CycleV2;

TEST_CASE("Spectral frame transform stage preserves capture and reconstruction",
        "[cycle-v2][runtime][spectral-frame][transform]") {
    constexpr int frameSize = 16;
    constexpr int activeHarmonicCount = frameSize / 2 - 1;
    SpectralFrameTransformStage stage;
    REQUIRE_FALSE(stage.prepare(3));
    REQUIRE(stage.prepare(frameSize));
    Transform* transform = stage.transformFor(frameSize);
    REQUIRE(transform != nullptr);
    REQUIRE(stage.transformFor(frameSize * 2) == nullptr);

    std::vector<float> time((size_t) frameSize);
    std::vector<float> expected((size_t) frameSize);
    for (int index = 0; index < frameSize; ++index) {
        time[(size_t) index] = std::sin(
                MathConstants<float>::twoPi * 2.f * (float) index / frameSize);
    }
    expected = time;
    std::vector<float> magnitude((size_t) frameSize / 2 + 1);
    std::vector<float> phase(magnitude.size());
    std::vector<float> reconstructed((size_t) frameSize);

    CycleDsp::SpectralStageCaptureRecorder recorder;
    REQUIRE(recorder.prepare(frameSize, 0));
    const CycleDsp::SpectralFrameCapture capture(&recorder, 0, 0, 48);
    auto rightTime = time;
    auto rightMagnitude = magnitude;
    auto rightPhase = phase;
    const int binCount = (int) magnitude.size();
    for (float offset : { 0.f, 0.5f, 0.f }) {
        recorder.reset();
        rightTime.back() = time.back() + offset;
        stage.forward(
                *transform,
                { { time.data(), frameSize }, { rightTime.data(), frameSize } },
                { { magnitude.data(), binCount }, { rightMagnitude.data(), binCount } },
                { { phase.data(), binCount }, { rightPhase.data(), binCount } },
                activeHarmonicCount,
                capture);
        REQUIRE((magnitude == rightMagnitude) == (offset == 0.f));
        const auto* right = recorder.record(CycleDsp::SpectralStage::ForwardFft, 1);
        REQUIRE(right != nullptr);
        for (int i = 0; i < activeHarmonicCount; ++i) {
            REQUIRE(right->primary[i] == rightMagnitude[i + 1]);
            REQUIRE(right->secondary[i] == rightPhase[i + 1]);
        }

        std::vector<float> referenceMagnitude(magnitude.size());
        std::vector<float> referencePhase(phase.size());
        transform->forward({ rightTime.data(), frameSize });
        transform->copyFullPolarSpectrumTo(
                { referenceMagnitude.data(), binCount }, { referencePhase.data(), binCount });
        REQUIRE(rightMagnitude == referenceMagnitude);
        REQUIRE(rightPhase == referencePhase);
    }
    stage.inverse(
            *transform,
            { magnitude.data(), (int) magnitude.size() },
            { phase.data(), (int) phase.size() },
            { reconstructed.data(), frameSize },
            activeHarmonicCount,
            false,
            capture,
            0);

    const auto* forward = recorder.record(CycleDsp::SpectralStage::ForwardFft, 0);
    const auto* postLayer = recorder.record(
            CycleDsp::SpectralStage::PostLayerSpectrum, 0);
    const auto* inverse = recorder.record(
            CycleDsp::SpectralStage::ReconstructedFrame, 0);
    REQUIRE(forward != nullptr);
    REQUIRE(postLayer != nullptr);
    REQUIRE(inverse != nullptr);
    REQUIRE(forward->primary.size() == activeHarmonicCount);
    REQUIRE(postLayer->primary.size() == activeHarmonicCount);
    REQUIRE(inverse->primary.size() == frameSize);
    for (int index = 0; index < frameSize; ++index) {
        REQUIRE(reconstructed[(size_t) index]
                == Catch::Approx(expected[(size_t) index]).margin(1.0e-5f));
    }
}

TEST_CASE("Inverse sharing includes DC and every retained magnitude and phase bin",
        "[cycle-v2][runtime][spectral-frame][transform]") {
    float left[5] {}, right[5] {}, leftPhase[5] {}, rightPhase[5] {};
    const StereoBuffer magnitude({ left, 5 }, { right, 5 });
    const StereoBuffer phase({ leftPhase, 5 }, { rightPhase, 5 });
    REQUIRE(SpectralFrameTransformStage::identicalSpectrum(magnitude, {}, 5));
    right[0] = 1.f;
    REQUIRE_FALSE(SpectralFrameTransformStage::identicalSpectrum(magnitude, phase, 5));
    left[0] = 1.f;
    rightPhase[4] = 0.5f;
    REQUIRE_FALSE(SpectralFrameTransformStage::identicalSpectrum(magnitude, phase, 5));
    REQUIRE(SpectralFrameTransformStage::identicalSpectrum(magnitude, phase, 4));
    right[3] = 0.25f;
    REQUIRE_FALSE(SpectralFrameTransformStage::identicalSpectrum(magnitude, {}, 4));
}
