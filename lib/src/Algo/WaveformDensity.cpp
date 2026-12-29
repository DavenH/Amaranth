#include <cmath>

#include "Algo/WaveformDensity.h"
#include "Algo/Resampling.h"

namespace Amaranth {

WaveformDensity::WaveformDensity(int height, float y, float span) :
        top         (y)
    ,   bottom      (y + span)
    ,   scale       ((height - 1) / span)
    ,   differences (height + 1)
    ,   levels      (height) {
    clear();
}

void WaveformDensity::addTrace(Buffer<float> samples, float start, float end) {
    float previous = Resampling::lerpC(samples, start / samples.size());
    auto accumulate = [&](float next) {
        const float upper = 0.5f * (1.f - juce::jmax(previous, next));
        const float lower = 0.5f * (1.f - juce::jmin(previous, next));
        previous = next;
        if (!(lower >= top && upper <= bottom)) {
            return;
        }
        const int first = row(juce::jmax(top, upper));
        const int last = row(juce::jmin(bottom, lower));
        differences[first] += 1.f;
        differences[last + 1] -= 1.f;
    };
    for (int index = (int) start + 1; index <= (int) end; ++index) {
        accumulate(samples[index]);
    }
    if (end > (int) end || start == end) {
        accumulate(Resampling::lerpC(samples, end / samples.size()));
    }
}

Buffer<float> WaveformDensity::counts() {
    float count = 0.f;
    for (int y = 0; y < levels.size(); ++y) {
        count += differences[y];
        levels[y] = count;
    }
    return levels;
}

void WaveformDensity::normalize(Buffer<float> values) {
    values.add(1.f).ln();
    const float peak = values.max();
    if (peak > 0.f) {
        values.mul(1.f / peak);
    }
}

// One guard row on either side lets each shifted row contribute to both
// neighbours. Include the half weight for averaging each axis in the taps.
static constexpr float nearWeight = 0.75f * 0.5f;
static constexpr float farWeight = 0.25f * 0.5f;

PairedWaveformDensity::PairedWaveformDensity(int height, float y, float span) :
        rows     (height)
    ,   negative (height + 2, y - 1.25f * span / juce::jmax(1, height - 1),
                  span * (height + 1) / juce::jmax(1, height - 1))
    ,   positive (height + 2, y - 0.75f * span / juce::jmax(1, height - 1),
                  span * (height + 1) / juce::jmax(1, height - 1))
    ,   column   (height) {}

void PairedWaveformDensity::sampleColumn(Buffer<float> samples, double start, double end, float gain) {
    // Rebase before converting to float so long clips retain fractional endpoints.
    const int base = (int) start;
    const int length = (int) std::ceil(end) - base + 1;
    auto source = samples.section(base, length);
    if (gain != 1.f) {
        scaled.ensureSize(length);
        auto target = scaled.section(0, length);
        source.copyTo(target);
        target.mul(gain);
        source = target;
    }
    negative.clear();
    positive.clear();
    negative.addTrace(source, (float) (start - base), (float) (end - base));
    positive.addTrace(source, (float) (start - base), (float) (end - base));
    const auto a = negative.counts();
    const auto b = positive.counts();
    column.zero();
    column.addProduct(a.section(1, rows), nearWeight).addProduct(a.section(2, rows), farWeight);
    column.addProduct(b.section(1, rows), nearWeight).addProduct(b.section(0, rows), farWeight);
}

void PairedWaveformDensity::addTrace(Buffer<float> samples, double firstSample, double step,
        Buffer<float> grid, float gain) {
    if (rows < 1 || samples.empty() || grid.empty() || grid.size() % rows != 0 || step <= 0.) {
        return;
    }
    const int width = grid.size() / rows;
    const double last = samples.size() - 1.;
    const bool leftEdge = firstSample <= 0.;
    const bool rightEdge = firstSample + width * step >= last;
    // Include the incoming neighbour at tile seams. At a true source end
    // the closest shifted bin supplies both weights for that phase.
    for (const int direction : { -1, 1 }) {
        const int first = direction > 0 && !leftEdge ? -1 : 0;
        const int limit = direction < 0 && !rightEdge ? width + 1 : width;
        for (int x = first; x < limit; ++x) {
            const double phase = x + 0.25 * direction;
            sampleColumn(samples, juce::jlimit(0., last, firstSample + phase * step),
                    juce::jlimit(0., last, firstSample + (phase + 1.) * step), gain);
            if (juce::isPositiveAndBelow(x, width)) {
                const bool extend = (direction > 0 && x == 0 && leftEdge)
                        || (direction < 0 && x == width - 1 && rightEdge);
                grid.section(x * rows, rows).addProduct(column, extend ? 0.5f : nearWeight);
            }
            if (juce::isPositiveAndBelow(x + direction, width)) {
                grid.section((x + direction) * rows, rows).addProduct(column, farWeight);
            }
        }
    }
}

}
