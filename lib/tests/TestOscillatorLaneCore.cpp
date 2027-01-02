#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <Audio/CycleDsp/CyclicFrameLaneRenderer.h>
#include <Audio/CycleDsp/FixedTimeCyclicFrameCompositor.h>
#include <Audio/CycleDsp/OscillatorLaneCore.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <Util/NumberUtils.h>

using Catch::Matchers::WithinAbs;

TEST_CASE("Oscillator lane pitch preserves the Cycle 1 angle-delta contract",
        "[cycle-dsp][oscillator-lane]") {
    const double middleC = CycleDsp::OscillatorLaneCore::angleDelta(60, 0.f, 44100.0);
    const double octave = CycleDsp::OscillatorLaneCore::angleDelta(72, 0.f, 44100.0);
    const double detuned = CycleDsp::OscillatorLaneCore::angleDelta(60, 1200.f, 44100.0);

    REQUIRE_THAT(octave, WithinAbs(middleC * 2.0, 1.0e-12));
    REQUIRE_THAT(detuned, WithinAbs(middleC * 2.0, 1.0e-12));
    REQUIRE_THAT(
            CycleDsp::OscillatorLaneCore::angleDeltaForPitchUnit(
                    60, 0.f, 0.75f, 44100.0),
            WithinAbs(
                    CycleDsp::OscillatorLaneCore::angleDelta(66, 0.f, 44100.0),
                    1.0e-12));
    REQUIRE(CycleDsp::OscillatorLaneCore::angleDelta(60, 0.f, 0.0) == 0.0);
}

TEST_CASE("Oscillator neutral clock retains the Cycle 1 frequency precision",
        "[cycle-dsp][oscillator-lane][parity]") {
    const float legacyFrequency = (float) NumberUtils::noteToFrequency(48);

    REQUIRE(CycleDsp::OscillatorLaneCore::legacyNeutralAngleDelta(36, 44100.0)
            == (double) legacyFrequency / 44100.0);
}

TEST_CASE("Chained lane scheduling retains fractional cycle boundaries",
        "[cycle-dsp][oscillator-lane]") {
    CycleDsp::ChainedCycleState state;
    const double angleDelta = 1.0 / 100.25;

    CycleDsp::OscillatorLaneCore::advanceChainedCycle(state, angleDelta);
    REQUIRE(state.samplesThisCycle == 100);
    REQUIRE(state.sampledFrontier == 100);
    REQUIRE_THAT(state.cumulativePosition, WithinAbs(100.25, 1.0e-12));

    CycleDsp::OscillatorLaneCore::advanceChainedCycle(state, angleDelta);
    REQUIRE(state.samplesThisCycle == 100);
    REQUIRE(state.sampledFrontier == 200);
    REQUIRE_THAT(state.cumulativePosition, WithinAbs(200.5, 1.0e-12));

    CycleDsp::OscillatorLaneCore::advanceChainedCycle(state, angleDelta);
    REQUIRE(state.samplesThisCycle == 100);
    REQUIRE(state.sampledFrontier == 300);

    CycleDsp::OscillatorLaneCore::advanceChainedCycle(state, angleDelta);
    REQUIRE(state.samplesThisCycle == 101);
    REQUIRE(state.sampledFrontier == 401);
}

TEST_CASE("Control frame stride preserves the Cycle 1 cycle-clocked contract",
        "[cycle-dsp][oscillator-lane][control-rate][parity]") {
    REQUIRE(CycleDsp::OscillatorLaneCore::controlFrameStride(16, 168.5) == 1);
    REQUIRE(CycleDsp::OscillatorLaneCore::controlFrameStride(256, 168.5) == 2);
    REQUIRE(CycleDsp::OscillatorLaneCore::controlFrameStride(1024, 168.5) == 6);
    REQUIRE(CycleDsp::OscillatorLaneCore::controlFrameStride(0, 168.5) == 1);
    REQUIRE(CycleDsp::OscillatorLaneCore::controlFrameStride(256, 0.0) == 1);
}

TEST_CASE("Interpolated frame position preserves the Cycle 1 precision boundary",
        "[cycle-dsp][oscillator-lane][interpolation][parity]") {
    REQUIRE(CycleDsp::OscillatorLaneCore::interpolatedFramePortion(
            true,
            5,
            4,
            1000.0,
            750.0,
            500.0) == 0.25f);

    const double futurePosition = 25575.57837117975;
    const double lanePosition = 25322.469779209365;
    const double frameInterval = 331.39172955174166;
    const float legacyPortion = (float) (1.0
            - (futurePosition - lanePosition) / (float) frameInterval);
    const float doubleIntervalPortion = (float) (1.0
            - (futurePosition - lanePosition) / frameInterval);
    REQUIRE(legacyPortion != doubleIntervalPortion);
    REQUIRE(CycleDsp::OscillatorLaneCore::interpolatedFramePortion(
            false,
            31,
            2,
            futurePosition,
            lanePosition,
            frameInterval) == legacyPortion);
}

TEST_CASE("Shared spectral scheduling preserves Cycle 1 lane saturation",
        "[cycle-dsp][oscillator-lane][scheduling][parity]") {
    REQUIRE_FALSE(CycleDsp::OscillatorLaneCore::sharedFrameSaturated(
            false, 0, 0, 999.99, 1000.0));
    REQUIRE(CycleDsp::OscillatorLaneCore::sharedFrameSaturated(
            false, 0, 0, 1000.0, 1000.0));
    REQUIRE(CycleDsp::OscillatorLaneCore::laneWithinSharedFrame(
            false, 0, 0, 999.99, 1000.0));
    REQUIRE_FALSE(CycleDsp::OscillatorLaneCore::laneWithinSharedFrame(
            false, 0, 0, 1000.0, 1000.0));

    REQUIRE_FALSE(CycleDsp::OscillatorLaneCore::sharedFrameSaturated(
            true, 3, 4, 2000.0, 1000.0));
    REQUIRE(CycleDsp::OscillatorLaneCore::sharedFrameSaturated(
            true, 4, 4, 0.0, 1000.0));
    REQUIRE(CycleDsp::OscillatorLaneCore::laneWithinSharedFrame(
            true, 3, 4, 2000.0, 1000.0));
    REQUIRE_FALSE(CycleDsp::OscillatorLaneCore::laneWithinSharedFrame(
            true, 4, 4, 0.0, 1000.0));
}

TEST_CASE("Cyclic frame composition preserves the unshifted first cycle",
        "[cycle-dsp][oscillator-lane][cyclic-frame]") {
    float currentData[] { 10.f, 11.f, 12.f, 13.f, 14.f, 15.f, 16.f, 17.f };
    float previousData[] { 0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f };
    float fadeInData[] { 0.f, 0.25f, 0.75f, 1.f };
    float fadeOutData[] { 1.f, 0.75f, 0.25f, 0.f };
    float biasedData[8] {};
    float shiftedCurrentData[8] {};
    float shiftedPreviousData[8] {};
    float previousHalfData[4] {};
    float lastLerpHalfData[4] {};

    const auto composed = CycleDsp::CyclicFrameLaneRenderer::compose(
            { Buffer<float>(currentData, 8),
                    Buffer<float>(previousData, 8),
                    Buffer<float>(fadeInData, 4),
                    Buffer<float>(fadeOutData, 4),
                    0.25f,
                    0.f,
                    true,
                    false },
            { Buffer<float>(lastLerpHalfData, 4) },
            { Buffer<float>(biasedData, 8),
                    Buffer<float>(shiftedCurrentData, 8),
                    Buffer<float>(shiftedPreviousData, 8),
                    Buffer<float>(previousHalfData, 4) });

    REQUIRE(composed.size() == 8);
    for (int i = 0; i < composed.size(); ++i) {
        REQUIRE(composed[i] == previousData[i]);
    }
}

TEST_CASE("Cyclic frame fades preserve the Cycle 1 half-frame contract",
        "[cycle-dsp][oscillator-lane][cyclic-frame]") {
    float fadeInData[4] {};
    float fadeOutData[4] {};
    REQUIRE(CycleDsp::CyclicFrameLaneRenderer::makeHalfFrameFades(
            8,
            Buffer<float>(fadeInData, 4),
            Buffer<float>(fadeOutData, 4)));

    REQUIRE(fadeInData[0] == Catch::Approx(0.f).margin(1.0e-6f));
    REQUIRE(fadeInData[3] == Catch::Approx(1.f).margin(1.0e-6f));
    for (int i = 0; i < 4; ++i) {
        REQUIRE(fadeInData[i] + fadeOutData[i]
                == Catch::Approx(1.f).margin(1.0e-6f));
    }
}

TEST_CASE("Cyclic frame composition rotates and seeds the first shifted cycle",
        "[cycle-dsp][oscillator-lane][cyclic-frame]") {
    float currentData[] { 10.f, 11.f, 12.f, 13.f, 14.f, 15.f, 16.f, 17.f };
    float previousData[] { 0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f };
    float fadeInData[] { 0.f, 0.25f, 0.75f, 1.f };
    float fadeOutData[] { 1.f, 0.75f, 0.25f, 0.f };
    float biasedData[8] {};
    float shiftedCurrentData[8] {};
    float shiftedPreviousData[8] {};
    float previousHalfData[4] {};
    float lastLerpHalfData[4] {};
    const float expected[] { 6.f, 7.f, 0.f, 1.f, 2.f, 3.f, 4.f, 5.f };

    const auto composed = CycleDsp::CyclicFrameLaneRenderer::compose(
            { Buffer<float>(currentData, 8),
                    Buffer<float>(previousData, 8),
                    Buffer<float>(fadeInData, 4),
                    Buffer<float>(fadeOutData, 4),
                    0.25f,
                    0.f,
                    true,
                    true },
            { Buffer<float>(lastLerpHalfData, 4) },
            { Buffer<float>(biasedData, 8),
                    Buffer<float>(shiftedCurrentData, 8),
                    Buffer<float>(shiftedPreviousData, 8),
                    Buffer<float>(previousHalfData, 4) });

    for (int i = 0; i < composed.size(); ++i) {
        REQUIRE(composed[i] == expected[i]);
    }
    for (int i = 0; i < 4; ++i) {
        REQUIRE(lastLerpHalfData[i] == expected[i]);
    }
}

TEST_CASE("Cyclic frame composition interpolates and crossfades subsequent cycles",
        "[cycle-dsp][oscillator-lane][cyclic-frame]") {
    float currentData[] { 10.f, 11.f, 12.f, 13.f, 14.f, 15.f, 16.f, 17.f };
    float previousData[] { 0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f };
    float fadeInData[] { 0.f, 0.25f, 0.75f, 1.f };
    float fadeOutData[] { 1.f, 0.75f, 0.25f, 0.f };
    float biasedData[8] {};
    float shiftedCurrentData[8] {};
    float shiftedPreviousData[8] {};
    float previousHalfData[4] {};
    float lastLerpHalfData[] { 1.f, 2.f, 3.f, 4.f };
    const float expected[] { 1.f, 3.f, 6.f, 8.f, 9.f, 10.f, 11.f, 12.f };
    const float expectedNextHalf[] { 5.f, 6.f, 7.f, 8.f };

    const auto composed = CycleDsp::CyclicFrameLaneRenderer::compose(
            { Buffer<float>(currentData, 8),
                    Buffer<float>(previousData, 8),
                    Buffer<float>(fadeInData, 4),
                    Buffer<float>(fadeOutData, 4),
                    0.f,
                    0.5f,
                    false,
                    false },
            { Buffer<float>(lastLerpHalfData, 4) },
            { Buffer<float>(biasedData, 8),
                    Buffer<float>(shiftedCurrentData, 8),
                    Buffer<float>(shiftedPreviousData, 8),
                    Buffer<float>(previousHalfData, 4) });

    for (int i = 0; i < composed.size(); ++i) {
        REQUIRE(composed[i] == expected[i]);
    }
    for (int i = 0; i < 4; ++i) {
        REQUIRE(lastLerpHalfData[i] == expectedNextHalf[i]);
    }
}

TEST_CASE("Fixed-time frame clock emits absolute sample frontiers",
        "[cycle-dsp][oscillator-lane][fixed-time-control]") {
    CycleDsp::FixedTimeFrameClock clock;
    REQUIRE(clock.prepare(16));

    for (uint64_t sample = 0; sample < 65; ++sample) {
        const bool expected = sample == 16 || sample == 32
                || sample == 48 || sample == 64;
        REQUIRE(clock.isFrontier(sample) == expected);
        if (clock.isFrontier(sample)) {
            clock.advance();
        }
    }
    REQUIRE(clock.nextFrontier() == 80);
}

TEST_CASE("Fixed-time cyclic frame weights form a complementary transition",
        "[cycle-dsp][oscillator-lane][fixed-time-control]") {
    float weightData[17] {};
    REQUIRE(CycleDsp::FixedTimeCyclicFrameCompositor::makeRaisedCosineWeights(
            16,
            Buffer<float>(weightData, 17)));

    REQUIRE(weightData[0] == 0.f);
    REQUIRE(weightData[8] == Catch::Approx(0.5f).margin(1.0e-6f));
    REQUIRE(weightData[16] == 1.f);
    for (const float weight : weightData) {
        REQUIRE(weight + (1.f - weight)
                == Catch::Approx(1.f).margin(1.0e-6f));
    }
}

TEST_CASE("Fixed-time cyclic frame composition samples both frames at one phase",
        "[cycle-dsp][oscillator-lane][fixed-time-control]") {
    float frameData[] { 0.f, 1.f, 0.f, -1.f, 0.f, 1.f, 0.f, -1.f };
    float oppositeData[] { 0.f, -1.f, 0.f, 1.f, 0.f, -1.f, 0.f, 1.f };
    const Buffer<float> frame(frameData, 8);
    const Buffer<float> opposite(oppositeData, 8);

    const float sampled = CycleDsp::FixedTimeCyclicFrameCompositor::samplePeriodicFrame(
            frame,
            0.125);
    REQUIRE(sampled == Catch::Approx(1.f));
    REQUIRE(CycleDsp::FixedTimeCyclicFrameCompositor::compose({
            frame,
            frame,
            0.125,
            0.37f
    }) == sampled);
    REQUIRE(CycleDsp::FixedTimeCyclicFrameCompositor::compose({
            frame,
            opposite,
            0.125,
            0.5f
    }) == Catch::Approx(0.f).margin(1.0e-6f));
}

TEST_CASE("Fixed-time stereo transitions match independent channel sampling",
        "[cycle-dsp][oscillator-lane][fixed-time-control][parity]") {
    float left[] { 0.f, 1.f, 0.f, -1.f, 0.f, 0.5f, -1.f, 0.f, 2.f };
    float right[] { 0.f, 1.f, 0.f, -1.f, 0.f, 0.5f, -1.f, 0.f, 3.f };
    float nextLeft[] { 1.f, -1.f, 0.f, 1.f, 0.f, 1.f, 0.f, -1.f };
    float nextRight[] { 1.f, -1.f, 0.f, 1.f, 0.f, 1.f, 0.f, -1.f };
    const std::array previous { Buffer<float>(left, 9), Buffer<float>(right, 9) };
    const std::array target { Buffer<float>(nextLeft, 8), Buffer<float>(nextRight, 8) };
    CycleDsp::FixedTimeCyclicFrameCompositor compositor;
    for (int channels = 0; channels < 4; ++channels) {
        right[7] = (channels & 1) ? 1.f : 0.f;
        nextRight[0] = (channels & 2) ? -1.f : 1.f;
        compositor.setFrames(previous, target, 8);
        for (const double phase : { 0.0, 0.03125, 0.25, 0.875, 0.9375, 0.9999, 1.0 }) {
            for (const float weight : { 0.f, 0.375f, 1.f }) {
                const auto stereo = compositor.composeStereo(phase, weight);
                for (size_t channel = 0; channel < 2; ++channel) {
                    REQUIRE(stereo[channel] == CycleDsp::FixedTimeCyclicFrameCompositor::compose({
                            previous[channel].withSize(8), target[channel], phase, weight }));
                }
            }
        }
    }

    compositor.setFrames(previous, target, 16);
    const std::array silence { 0.f, 0.f };
    REQUIRE(compositor.composeStereo(0.125, 0.5f) == silence);
}

TEST_CASE("Cubic frame blends use four phase-aligned snapshots and restart with a full attack",
        "[cycle-dsp][oscillator-lane][fixed-time-control]") {
    using Compositor = CycleDsp::FixedTimeCyclicFrameCompositor;
    using Mode = CycleDsp::FrameInterpolation;
    const auto cat = Compositor::makeCubicWeights(Mode::CatmullRom, 16);
    const auto spline = Compositor::makeCubicWeights(Mode::CubicBSpline, 16);
    REQUIRE(cat.size() == 17);
    REQUIRE(spline.size() == 17);
    REQUIRE(Compositor::makeCubicWeights(Mode::RaisedCosine, 16).empty());

    Compositor compositor;
    float samples[4][2][16] {};
    const auto frame = [&](int slot) {
        return std::array {
            Buffer<float>(samples[slot][0], 16),
            Buffer<float>(samples[slot][1], 16)
        };
    };
    // A single stereo impulse travels through otherwise mono history.
    samples[0][0][4] = 1.f;
    samples[0][1][4] = -0.5f;
    const auto check = [&](Compositor::CubicWeights weights, float expected) {
        const auto stereo = compositor.composeStereo(0.25, weights);
        REQUIRE(stereo[0] == Catch::Approx(expected).margin(1.e-6));
        REQUIRE(stereo[1] == Catch::Approx(-0.5f * expected).margin(1.e-6));
    };

    compositor.setFrames(frame(1), frame(1), 16);
    compositor.advanceFrame(frame(0));
    check(cat[8], -1.f / 16.f);
    check(spline[8], 1.f / 48.f);
    compositor.advanceFrame(frame(2));
    check(cat[16], 1.f);
    check(spline[16], 4.f / 6.f);
    compositor.advanceFrame(frame(3));
    check(cat[0], 1.f);
    check(spline[0], 4.f / 6.f);
    check(cat[8], 9.f / 16.f);
    check(spline[8], 23.f / 48.f);
    compositor.advanceFrame(frame(1));
    check(cat[8], -1.f / 16.f);
    check(spline[8], 1.f / 48.f);
    compositor.setFrames(frame(0), frame(0), 16);
    check(cat[0], 1.f);
    check(spline[0], 1.f);
}

TEST_CASE("Fixed-time frame rotation preserves periodic samples as size and stereo content change",
        "[cycle-dsp][oscillator-lane][fixed-time-control][unison][parity]") {
    using Compositor = CycleDsp::FixedTimeCyclicFrameCompositor;
    Compositor compositor;
    compositor.prepare();
    float samples[2][2][32] {};
    const auto frame = [&](int slot, int size) {
        return std::array {
            Buffer<float>(samples[slot][0], size),
            Buffer<float>(samples[slot][1], size)
        };
    };

    // Reuse the same backing storage across frame sizes.
    for (int size : { 16, 32, 4, 8 }) {
        auto previous = frame(0, size);
        auto target = frame(1, size);
        for (int step = 0; step < 6; ++step) {
            if (step > 0) {
                std::swap(previous, target);
            }
            for (int i = 0; i < size; ++i) {
                const float value = (float) ((i * 7 + step * 3) % 17) / 17.f;
                target[0][i] = value;
                target[1][i] = step % 3 == 0 ? value : -value;
            }
            if (step == 0) {
                compositor.setFrames(previous, target, size);
            } else {
                compositor.advanceFrame(target);
            }
            for (double phase : { 0.0, 0.001, 0.375, 0.637, 0.9999, 1.0 }) {
                for (float weight : { 0.f, 0.375f, 1.f }) {
                    CAPTURE(size, step, phase, weight);
                    const auto stereo = compositor.composeStereo(phase, weight);
                    for (size_t channel = 0; channel < 2; ++channel) {
                        REQUIRE(stereo[channel] == Compositor::compose({
                                previous[channel], target[channel], phase, weight }));
                    }
                }
            }
        }
    }
}

TEST_CASE("Fixed-time Unison lookup matches the legacy rotated static frame",
        "[cycle-dsp][oscillator-lane][fixed-time-control][unison][parity]") {
    constexpr int frameSize = 32;
    float frameData[frameSize] {};
    float fadeData[frameSize / 2] {};
    float biasedData[frameSize] {};
    float shiftedCurrentData[frameSize] {};
    float shiftedPreviousData[frameSize] {};
    float previousHalfData[frameSize / 2] {};
    float lastLerpHalfData[frameSize / 2] {};
    for (int index = 0; index < frameSize; ++index) {
        frameData[index] = (float) ((index * 7) % 13) / 13.f;
    }

    CycleDsp::UnisonGroupConfiguration configuration;
    configuration.order = 8;
    configuration.phaseSpread = 1.f;
    const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
    REQUIRE(layout.order == 8);

    for (int laneIndex = 0; laneIndex < layout.order; ++laneIndex) {
        const auto rotated = CycleDsp::CyclicFrameLaneRenderer::compose(
                { Buffer<float>(frameData, frameSize),
                        Buffer<float>(frameData, frameSize),
                        Buffer<float>(fadeData, frameSize / 2),
                        Buffer<float>(fadeData, frameSize / 2),
                        layout[laneIndex].phaseCycles,
                        0.f,
                        true,
                        true },
                { Buffer<float>(lastLerpHalfData, frameSize / 2) },
                { Buffer<float>(biasedData, frameSize),
                        Buffer<float>(shiftedCurrentData, frameSize),
                        Buffer<float>(shiftedPreviousData, frameSize),
                        Buffer<float>(previousHalfData, frameSize / 2) });
        REQUIRE(!rotated.empty());
        const double lookupPhase
                = CycleDsp::CyclicFrameLaneRenderer::periodicLookupPhase(
                        frameSize,
                        layout[laneIndex].phaseCycles,
                        true);
        const float sampled = CycleDsp::FixedTimeCyclicFrameCompositor
                ::samplePeriodicFrame(
                        Buffer<float>(frameData, frameSize),
                        lookupPhase);
        REQUIRE(sampled == Catch::Approx(rotated[frameSize - 3]).margin(1.0e-6f));
    }
    REQUIRE(CycleDsp::CyclicFrameLaneRenderer::periodicLookupPhase(
            frameSize,
            0.25f,
            false) == (double) (frameSize - 3) / frameSize);
}

TEST_CASE("Periodic frame rendering supports large sampling ratios and a fractional cycle boundary",
        "[cycle-dsp][oscillator-lane][legato]") {
    constexpr int frameSize = 2048;
    float frameData[frameSize] {};
    float outputData[32] {};
    Buffer<float> frame(frameData, frameSize);
    frame.ramp(0.f, juce::MathConstants<float>::twoPi / frameSize).sin();
    CycleDsp::FixedTimeCyclicFrameCompositor::renderPeriodicFrame(
            frame, Buffer<float>(outputData, 32), -1. / 128., 1. / 32.);
    float peak {};
    for (int sample = 0; sample < 32; ++sample) {
        const double expected = std::sin(juce::MathConstants<double>::twoPi
                * (-1. / 128. + sample / 32.));
        REQUIRE(outputData[sample] == Catch::Approx(expected).margin(1.e-5));
        peak = std::max(peak, std::abs(outputData[sample]));
    }
    REQUIRE(peak > .99f);
    REQUIRE(peak <= 1.0001f);
}

TEST_CASE("Periodic playback tracks a detuned upper harmonic through pitch bend",
        "[cycle-dsp][oscillator-lane][fixed-time-control]") {
    constexpr int size = 256;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    float data[size];
    for (int i = 0; i < size; ++i) {
        data[i] = (float) std::sin(twoPi * 42 * i / size);
    }
    for (double cents : { -6., 6. }) {
        double phase = 0.;
        double error = 0.;
        double energy = 0.;
        for (int i = 0; i < 48000; ++i) {
            const double bend = 200. * std::sin(twoPi * i / 48000.);
            phase += 391.99543598 * std::exp2((cents + bend) / 1200.) / 48000.;
            phase -= std::floor(phase);
            const double reference = std::sin(twoPi * 42 * phase);
            const double sample = CycleDsp::FixedTimeCyclicFrameCompositor::samplePeriodicFrame(
                    { data, size }, phase);
            error += (reference - sample) * (reference - sample);
            energy += reference * reference;
        }
        REQUIRE(error / energy < 1.e-10);
    }
}
