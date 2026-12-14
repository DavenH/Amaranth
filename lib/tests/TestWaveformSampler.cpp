#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>

#include <Array/ScopedAlloc.h>
#include <Array/VecOps.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Curve/Rasterization/Sampling/WaveformSampler.h>

namespace {
    struct LinearWaveform {
        LinearWaveform() {
            waveform.place(memory, 5);
            for (int i = 0; i < 5; ++i) {
                const float x = -1.f + (float) i;
                waveform.waveX[i] = x;
                waveform.waveY[i] = 2.f * x + 1.f;
                waveform.diffX[i] = i < 4 ? 1.f : 0.f;
                waveform.slope[i] = i < 4 ? 2.f : 0.f;
                waveform.area[i] = i < 4
                        ? 0.5f * (waveform.waveY[i] + (2.f * (x + 1.f) + 1.f))
                        : 0.f;
            }
            waveform.zeroIndex = 1;
            waveform.oneIndex = 2;
        }

        ScopedAlloc<float> memory;
        Rasterization::WaveformBuffers waveform;
    };
}

TEST_CASE("Waveform scalar sampling has explicit half-open bounds", "[rasterization][sampling]") {
    LinearWaveform linear;
    int cursor = -7;

    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, false, -1., cursor) == Catch::Approx(-1.f));
    REQUIRE(cursor == 1);
    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, false, 0.25, cursor) == Catch::Approx(1.5f));
    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, false, std::nextafter(3.f, 0.f), cursor) == Catch::Approx(7.f));

    cursor = 99;
    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, false, 3., cursor) == Catch::Approx(0.f));
    REQUIRE(cursor == 0);
    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, false, std::nextafter(-1.f, -2.f), cursor) == Catch::Approx(0.f));
    REQUIRE(Rasterization::WaveformSampler::sampleAt(
            linear.waveform, true, 0.25, cursor) == Catch::Approx(0.f));
}

TEST_CASE("Waveform bulk samplers agree for an analytic linear waveform", "[rasterization][sampling]") {
    LinearWaveform linear;
    Rasterization::SamplerView sampler(linear.waveform, true);
    ScopedAlloc<float> memory(12);
    Buffer<float> intervals = memory.place(3);
    Buffer<float> direct = memory.place(3);
    Buffer<float> even = memory.place(3);
    Buffer<float> integrated = memory.place(3);
    intervals[0] = 0.f;
    intervals[1] = 0.5f;
    intervals[2] = 1.f;

    sampler.sampleAtIntervals(intervals, direct);
    const double nextPhase = sampler.sampleWithInterval(even, 0.5, 0.);
    const float nextIntegratedPhase = sampler.samplePerfectly(0.5, integrated, 0.25);

    for (int i = 0; i < 3; ++i) {
        REQUIRE(direct[i] == Catch::Approx(1.f + (float) i));
        REQUIRE(even[i] == Catch::Approx(direct[i]));
        REQUIRE(integrated[i] == Catch::Approx(1.5f + (float) i));
    }
    REQUIRE(nextPhase == Catch::Approx(0.5));
    REQUIRE(nextIntegratedPhase == Catch::Approx(-0.25f));
}

TEST_CASE("Sparse intervals select the last coincident knot and preserve repeated positions",
        "[rasterization][sampling]") {
    ScopedAlloc<float> memory;
    Rasterization::WaveformBuffers wave;
    wave.place(memory, 101);
    wave.zeroIndex = 70;
    for (int i = 0; i < 101; ++i) {
        wave.waveX[i] = (float) i;
        wave.waveY[i] = (float) (i * i);
        wave.slope[i] = (float) (2 * i + 1);
    }
    wave.waveX[66] = 65.f;
    wave.slope[66] = (wave.waveY[67] - wave.waveY[66]) / 2.f;

    float positions[] { 0.f, 0.5f, 65.f, 65.f, 66.f, 99.5f };
    float output[6] {};
    Rasterization::WaveformSampler::sampleAtIntervals(wave, { positions, 6 }, { output, 6 });

    int cursor = 0;
    for (int i = 0; i < 6; ++i) {
        REQUIRE(output[i] == Rasterization::WaveformSampler::sampleAt(wave, false, positions[i], cursor));
    }
    REQUIRE(output[2] == wave.waveY[66]);
}

TEST_CASE("Knot-only interval sampling keeps the width floor after coincident knots",
        "[rasterization][sampling]") {
    float x[] { -1.f, 0.f, 0.f, 0.5e-6f, 1.f };
    float y[] { -1.f, 1.f, 2.f, 3.f, 4.f };
    Rasterization::WaveformBuffers wave({ x, 5 }, { y, 5 }, {}, {}, {}, 0, 3);
    float positions[] { 0.f, 0.25e-6f, 0.25e-6f, 0.5e-6f };
    float output[4] {};
    Rasterization::WaveformSampler::sampleAtIntervals(wave, { positions, 4 }, { output, 4 });
    REQUIRE(output[0] == 2.f);
    REQUIRE(output[1] == 2.25f);
    REQUIRE(output[2] == 2.25f);
    REQUIRE(output[3] == 3.f);

    positions[3] = 1.f;
    Rasterization::WaveformSampler::sampleAtIntervals(wave, { positions, 4 }, { output, 4 });
    for (float value : output) {
        REQUIRE(value == 0.f);
    }
}

TEST_CASE("Invalid interval batches clear all output even after a valid prefix",
        "[rasterization][sampling]") {
    LinearWaveform linear;
    for (float invalid : { -2.f, 0.f, 3.f, std::numeric_limits<float>::infinity(),
                           std::numeric_limits<float>::quiet_NaN() }) {
        float positions[] { -1.f, 0.5f, invalid, 2.f };
        float output[] { 9.f, 9.f, 9.f, 9.f };
        Rasterization::WaveformSampler::sampleAtIntervals(
                linear.waveform, { positions, 4 }, { output, 4 });
        for (float value : output) {
            REQUIRE(value == 0.f);
        }
    }
}

TEST_CASE("Uniform sampling crosses clustered knots and carries phase across blocks",
        "[rasterization][sampling]") {
    float x[] { -0.25f, 0.f, 0.25f, 0.25f, 0.26f, 0.28f, 0.5f, 1.f };
    float y[] { -1.f, 0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f };
    float slopes[] { 4.f, 4.f, 0.f, 100.f, 50.f, 0.f, 2.f };
    Rasterization::WaveformBuffers waveform {
        { x, 8 }, { y, 8 }, {}, { slopes, 7 }, {}, 5, 7
    };

    using Rasterization::WaveformSampler;
    float output[9] {};
    const double phase = WaveformSampler::sampleWithInterval(
            waveform, { output, 4 }, 0.125, -0.125);
    REQUIRE(phase == 0.375);
    const double wrapped = WaveformSampler::sampleWithInterval(
            waveform, { output + 4, 5 }, 0.125, phase);
    REQUIRE(wrapped == 0.0);
    const float expected[] { -0.5f, 0.f, 0.5f, 2.f, 4.f, 5.f, 5.25f, 5.5f, 5.75f };
    for (int i = 0; i < 9; ++i) {
        CAPTURE(i);
        REQUIRE(output[i] == expected[i]);
    }

    // The phase rounds to the knot in float, but still belongs to its left segment.
    const double justBefore = std::nextafter(0.25, 0.0);
    WaveformSampler::sampleWithInterval(waveform, { output, 1 }, 0.125, justBefore);
    REQUIRE(output[0] == 1.f);
}

TEST_CASE("Waveform bulk sampling fails safely and consistently", "[rasterization][sampling]") {
    LinearWaveform linear;
    ScopedAlloc<float> memory(9);
    Buffer<float> intervals = memory.place(3);
    Buffer<float> output = memory.place(3);
    intervals[0] = 0.f;
    intervals[1] = 1.f;
    intervals[2] = 0.5f;
    output.set(9.f);

    Rasterization::WaveformSampler::sampleAtIntervals(linear.waveform, intervals, output);
    REQUIRE(output[0] == 0.f);
    REQUIRE(output[1] == 0.f);
    REQUIRE(output[2] == 0.f);

    output.set(9.f);
    REQUIRE(Rasterization::WaveformSampler::sampleWithInterval(
            linear.waveform, output, 0., 0.25) == Catch::Approx(0.25));
    REQUIRE(output[0] == 0.f);
    REQUIRE(output[1] == 0.f);
    REQUIRE(output[2] == 0.f);

    output.set(9.f);
    REQUIRE(Rasterization::WaveformSampler::sampleWithInterval(
            linear.waveform, output, -0.5, 0.25) == Catch::Approx(0.25));
    REQUIRE(output[0] == 0.f);
    REQUIRE(output[1] == 0.f);
    REQUIRE(output[2] == 0.f);

    Rasterization::WaveformBuffers empty;
    Rasterization::SamplerView unavailable(empty, false);
    output.set(9.f);
    REQUIRE(unavailable.samplePerfectly(0.5, output, 0.25) == Catch::Approx(0.25f));
    REQUIRE(output[0] == 0.f);
    REQUIRE(output[1] == 0.f);
    REQUIRE(output[2] == 0.f);

    Buffer<float> noOutput;
    REQUIRE(unavailable.sampleWithInterval(noOutput, 0.5, 0.25) == Catch::Approx(0.25));
}

TEST_CASE("One-point waveforms are not sampleable", "[rasterization][sampling]") {
    ScopedAlloc<float> memory(5);
    Rasterization::WaveformBuffers onePoint;
    onePoint.place(memory, 1);
    onePoint.waveX[0] = 0.f;
    onePoint.waveY[0] = 1.f;

    REQUIRE_FALSE(Rasterization::WaveformSampler::isSampleable(onePoint));
    REQUIRE(Rasterization::WaveformSampler::sampleAt(onePoint, false, 0.) == 0.f);
}

TEST_CASE("Sparse harmonic positions keep their cursor and validation across batches",
        "[rasterization][sampling]") {
    constexpr int count = 301;
    ScopedAlloc<float> memory;
    Rasterization::WaveformBuffers wave;
    wave.place(memory, 4097);
    for (int i = 0; i < wave.waveX.size(); ++i) {
        wave.waveX[i] = (float) (i * 7) / 32768.f;
        wave.waveY[i] = (float) ((i * 31) % 73) / 73.f;
    }
    auto widths = wave.diffX.withSize(4096);
    auto slopes = wave.slope.withSize(4096);
    VecOps::sub(wave.waveX + 1, wave.waveX, widths);
    VecOps::sub(wave.waveY + 1, wave.waveY, slopes);
    slopes.div(widths);

    std::array<float, count> positions {};
    for (int i = 0; i < count; ++i) {
        positions[i] = (float) i / 400.f;
    }
    std::array<float, count> expected {};
    std::array<float, count> actual {};
    const Buffer<float> intervals(positions.data(), count);
    Rasterization::SamplerView(wave, true).sampleAtIntervals(intervals, { expected.data(), count });
    wave.slope.nullify();
    wave.diffX.nullify();
    wave.area.nullify();
    Rasterization::SamplerView sparse(wave, true);
    sparse.sampleAtIntervals(intervals, { actual.data(), count });
    REQUIRE(actual == expected);
    actual = positions;
    sparse.sampleAtIntervals({ actual.data(), count }, { actual.data(), count });
    REQUIRE(actual == expected);

    positions.back() = 0.f;
    sparse.sampleAtIntervals(intervals, { actual.data(), count });
    for (float value : actual) {
        REQUIRE(value == 0.f);
    }
}

TEST_CASE("Sparse harmonic hints follow moving knots and reject invalid batches",
        "[rasterization][sampling]") {
    float x[] { -1.f, 0.f, 0.5f, 0.5f, 1.f };
    float y[] { -1.f, 0.f, 1.f, 2.f, 4.f };
    Rasterization::WaveformBuffers wave({ x, 5 }, { y, 5 }, {}, {}, {}, 0, 3);
    Rasterization::SamplerView sampler(wave, true);
    float positions[] { 0.f, 0.25f, 0.5f, 0.5f, 0.75f };
    int hints[] { -1, 100, 2, 0, 3 };
    float output[5] {};
    const auto render = [&] {
        sampler.sampleAtIntervals({ positions, 5 }, { output, 5 }, { hints, 5 });
    };
    render();
    REQUIRE(output[1] == 0.5f);
    REQUIRE(output[2] == 2.f);
    REQUIRE(output[3] == 2.f);
    REQUIRE(output[4] == 3.f);

    // Retain the same positions while segments move in both directions.
    x[2] = 0.125f;
    x[3] = 0.625f;
    y[4] = 8.f;
    render();
    REQUIRE(output[1] == 1.25f);
    REQUIRE(output[2] == 1.75f);
    REQUIRE(output[3] == 1.75f);
    REQUIRE(output[4] == 4.f);

    positions[4] = 0.375f;
    render();
    for (float value : output) {
        REQUIRE(value == 0.f);
    }
}
