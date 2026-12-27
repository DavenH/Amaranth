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
        const int first = (int) ((juce::jmax(top, upper) - top) * scale);
        const int last = juce::jmin(levels.size() - 1, (int) ((juce::jmin(bottom, lower) - top) * scale));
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

}
