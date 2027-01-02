#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Algo/Oversampler.h>
#include <Algo/FirDecimator.h>
#include <App/MemoryPool.h>
#include <App/SingletonRepo.h>
#include <Array/ScopedAlloc.h>

namespace {
    float peakAbs(Buffer<float> buffer) {
        float peak = 0.f;

        for (float value : buffer) {
            peak = jmax(peak, std::abs(value));
        }

        return peak;
    }
}

TEST_CASE("Oversampler preserves low frequency amplitude", "[oversampler]") {
    SingletonRepo repo;
    repo.add(new MemoryPool(&repo));

    constexpr int size = 256;
    ScopedAlloc<float> memory(size);

    for (int factor : { 2, 4, 8 }) {
        Buffer<float> buffer(memory.get(), size);

        buffer.sin(1.f / 32.f);
        float before = peakAbs(buffer);

        Oversampler oversampler(&repo);
        oversampler.setOversampleFactor(factor);
        oversampler.startOversamplingBlock(buffer);
        oversampler.stopOversamplingBlock();

        REQUIRE(peakAbs(buffer) == Catch::Approx(before).margin(0.1f));
    }
}

TEST_CASE("FirDecimator wraps only the produced downsampled tail", "[oversampler]") {
    SingletonRepo repo;
    repo.add(new MemoryPool(&repo));

    constexpr int sourceSize = 64;
    constexpr int destinationSize = 32;
    constexpr int expectedTailSize = 16;
    std::array<float, sourceSize> sourceWithoutTail{};
    std::array<float, sourceSize> sourceWithTail{};
    std::array<float, destinationSize> withoutTail{};
    std::array<float, destinationSize> withTail{};

    sourceWithoutTail.fill(1.f);
    sourceWithTail.fill(1.f);

    FirDecimator withoutTailOversampler(&repo, 16);
    withoutTailOversampler.setOversampleFactor(2);
    withoutTailOversampler.sampleDown(
            { sourceWithoutTail.data(), sourceSize },
            { withoutTail.data(), destinationSize });

    FirDecimator withTailOversampler(&repo, 16);
    withTailOversampler.setOversampleFactor(2);
    withTailOversampler.sampleDown(
            { sourceWithTail.data(), sourceSize },
            { withTail.data(), destinationSize },
            true);

    bool wrappedSamplesChanged = false;
    for (int i = 0; i < expectedTailSize; ++i) {
        wrappedSamplesChanged |= withTail[i] != withoutTail[i];
    }
    REQUIRE(wrappedSamplesChanged);

    for (int i = expectedTailSize; i < destinationSize; ++i) {
        REQUIRE(withTail[i] == Catch::Approx(withoutTail[i]));
    }
}

TEST_CASE("Half-band oversampling preserves sample timing and the audio band", "[oversampler]") {
    constexpr int size = 512;
    ScopedAlloc<float> scratch(size * 16);
    ScopedAlloc<float> signal(size);
    Oversampler sampler;
    sampler.setMemoryBuffer(scratch);

    for (int factor : { 1, 2, 4, 8, 16 }) {
        CAPTURE(factor);
        sampler.setOversampleFactor(factor);
        signal.zero();
        signal[0] = 1;
        Buffer<float> view = signal;
        sampler.startOversamplingBlock(view);
        REQUIRE(view.size() == size * factor);
        sampler.stopOversamplingBlock();
        REQUIRE(view.get() == signal.get());
        REQUIRE(view.size() == size);
        const int delay = sampler.getLatencySamples();
        REQUIRE(std::max_element(signal.begin(), signal.end()) == signal.begin() + delay);
        if (factor == 8) {
            REQUIRE(delay == 65);
        }
        // The impulse must have zero residual phase after host compensation.
        for (int i = 0; i < delay; ++i) {
            REQUIRE(std::abs(signal[i] - signal[2 * delay - i]) < 1.e-6f);
        }
        for (int rate : { 44100, 48000 }) {
            for (int hz = 0; hz <= 20000; hz += 250) {
                double gain = 0;
                for (int i = 0; i < size; ++i) {
                    gain += signal[i] * std::cos(MathConstants<double>::twoPi * (i - delay) * hz / rate);
                }
                CAPTURE(rate, hz, gain);
                REQUIRE(std::abs(gain - 1) < (rate == 44100 && hz > 19500 ? 0.008 : 0.0002));
            }
        }
    }
}

TEST_CASE("Half-band oversampling rejects harmonics above Nyquist", "[oversampler]") {
    constexpr int rate = 48000;
    constexpr int size = 4800;
    ScopedAlloc<float> scratch(size * 16);
    ScopedAlloc<float> signal(size);
    Oversampler sampler;
    sampler.setMemoryBuffer(scratch);

    for (int factor : { 2, 4, 8, 16 }) {
        sampler.setOversampleFactor(factor);
        for (int hz : { 9000, 10000, 13000 }) {
            const double omega = MathConstants<double>::twoPi * hz / rate;
            for (int i = 0; i < size; ++i) {
                signal[i] = (float) std::sin(omega * i);
            }
            Buffer<float> view = signal;
            sampler.startOversamplingBlock(view);
            for (auto& sample : view) {
                sample = sample * sample * sample;
            }
            sampler.stopOversamplingBlock();
            // Skip startup and project the remaining whole cycles onto the
            // fundamental and the folded third harmonic of the cubic.
            const auto amplitude = [&](int harmonic) {
                double real = 0;
                double imag = 0;
                for (int i = size / 2; i < size; ++i) {
                    real += signal[i] * std::cos(harmonic * omega * i);
                    imag += signal[i] * std::sin(harmonic * omega * i);
                }
                return std::hypot(real, imag) * 4 / size;
            };
            CAPTURE(factor, hz);
            REQUIRE(amplitude(1) == Catch::Approx(0.75).margin(0.001));
            REQUIRE(amplitude(3) < 0.75 * 0.000032); // -90 dBc
        }
    }
}

TEST_CASE("Oversampler history follows the samples across irregular blocks and factor changes", "[oversampler]") {
    constexpr int size = 4103;
    ScopedAlloc<float> scratch(size * 16);
    Oversampler sampler;
    sampler.setMemoryBuffer(scratch);
    for (int factor : { 8, 1, 16, 2, 4 }) {
        CAPTURE(factor);
        sampler.setOversampleFactor(factor);
        const auto render = [&](int blockSize) {
            std::vector<float> result(size);
            Random random(780);
            for (auto& sample : result) {
                sample = random.nextFloat() - 0.5f;
            }
            for (int pos = 0; pos < size; pos += blockSize) {
                sampler.setOversampleFactor(factor);
                Buffer<float> view(result.data() + pos, jmin(blockSize, size - pos));
                sampler.startOversamplingBlock(view);
                view.mul(view);
                sampler.stopOversamplingBlock();
            }
            return result;
        };
        const auto reference = render(size);
        for (int frames : { 1, 17, 257, 511 }) {
            CAPTURE(frames);
            sampler.resetDelayLine();
            const auto result = render(frames);
            REQUIRE(std::equal(reference.begin(), reference.end(), result.begin(), [](float a, float b) {
                return std::abs(a - b) < 1.e-6f;
            }));
        }
    }
}

TEST_CASE("Streaming FIR keeps the filtered phase across uneven host blocks", "[oversampler]") {
    constexpr int count = 683;
    for (int factor : { 2, 4, 8 }) {
        CAPTURE(factor);
        ScopedAlloc<float> source(count * factor);
        ScopedAlloc<float> reference(count);
        ScopedAlloc<float> streamed(count);
        ScopedAlloc<float> split(count);
        source.sin(0.125f / (float) factor);

        FirDecimator filter(16 * factor);
        filter.setOversampleFactor(factor);
        filter.decimateBlock(source, streamed);
        filter.resetDelayLine();
        for (int i = 0; i < count; i += 73) {
            const int length = jmin(73, count - i);
            filter.decimateBlock(source.section(i * factor, length * factor), split.section(i, length));
        }
        filter.resetDelayLine();
        filter.sampleDown(source, reference);
        for (int i = 0; i < count; ++i) {
            REQUIRE(streamed[i] == split[i]);
            REQUIRE(streamed[i] == Catch::Approx(reference[i]).margin(1.e-6f));
        }
    }
}
