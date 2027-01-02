#pragma once

#include <array>
#include <cmath>
#include <vector>

#include "Array/Buffer.h"

#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace Amaranth {

// Prepare once off the audio thread. Callers supply contiguous taps and
// choose how the source extends past its boundaries (periodic, zero, etc.).
template<int taps, int phases>
class PolyphaseSinc {
public:
    static_assert(taps % 4 == 0 && taps > 0 && phases > 0);
    static constexpr int radius = taps / 2;
    using Row = std::array<float, taps>;

    struct Position {
        int index;
        const Row* row;
        float fraction;

        float apply(const float* samples) const {
          #if defined(__ARM_NEON) && defined(__aarch64__)
            auto a = vdupq_n_f32(0);
            auto b = vdupq_n_f32(0);
            for (int i = 0; i < taps; i += 4) {
                const auto input = vld1q_f32(samples + i);
                a = vfmaq_f32(a, input, vld1q_f32(row[0].data() + i));
                b = vfmaq_f32(b, input, vld1q_f32(row[1].data() + i));
            }
            return vaddvq_f32(vfmaq_n_f32(a, vsubq_f32(b, a), fraction));
          #else
            // Candidate for IPP builds, using read-only Buffer<float> views of
            // samples, row[0] and row[1] (taps elements each):
            //   const float a = input.dot(rowA);
            //   const float b = input.dot(rowB);
            //   return a + fraction * (b - a);
            // Benchmark both 16 and 64 taps on x86. Two calls read the input
            // twice, while the NEON loop shares each load across both rows.
            float value = 0.f;
            for (int i = 0; i < taps; ++i) {
                const auto j = (size_t) i;
                value += samples[i] * (row[0][j] + fraction * (row[1][j] - row[0][j]));
            }
            return value;
          #endif
        }
    };

    Position at(double position) const {
        const int index = (int) std::floor(position);
        const double phase = (position - index) * phases;
        const int row = juce::jmin(phases - 1, (int) phase);
        return { index - centre, rows.data() + row, (float) (phase - row) };
    }

    // The window is independent of cutoff. Share it across rate bands.
    struct Kaiser {
        explicit Kaiser(double beta) : weights(taps * phases + 1) {
            using Window = juce::dsp::WindowingFunction<double>;
            Window::fillWindowingTables(weights.data(), weights.size(), Window::kaiser, false, beta);
        }

        std::vector<double> weights;
    };

    void prepare(const Kaiser& window, double cutoff = 1.) {
        for (int phase = 0; phase <= phases; ++phase) {
            auto& row = rows[(size_t) phase];
            double sum = 0;
            for (int tap = 0; tap < taps; ++tap) {
                const int offset = (tap - centre) * phases - phase;
                const double x = juce::MathConstants<double>::pi * cutoff * offset / phases;
                const double sinc = offset == 0 ? 1.0 : std::sin(x) / x;
                const double weight = sinc * window.weights[(size_t) (offset + taps * phases / 2)];
                row[(size_t) tap] = (float) weight;
                sum += weight;
            }
            Buffer<float>(row.data(), taps).mul((float) (1.0 / sum));
        }
    }

private:
    static constexpr int centre = radius - 1;
    alignas(64) std::array<Row, phases + 1> rows {};
};

}
