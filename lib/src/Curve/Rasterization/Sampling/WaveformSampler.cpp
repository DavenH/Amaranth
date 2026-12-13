#include "WaveformSampler.h"

namespace Rasterization {
namespace {

struct IntervalCursor {
    const float* knots;
    int last;
    int right;
    float previous;

    bool advance(float x) {
        if (!(x >= previous && x < knots[last])) {
            return false;
        }
        previous = x;

        // Sparse harmonic positions can cross hundreds of knots at a time.
        constexpr int stride = 16;
        while (right < last - stride && x >= knots[right + stride]) {
            right += stride;
        }
        while (x >= knots[right]) {
            ++right;
        }
        return true;
    }
};

// Gather only the selected segments. Use the same vector division as a full bake
// because scalar division can round differently on Accelerate.
bool sampleKnots(
        const WaveformBuffers& waveform,
        Buffer<float> intervals,
        Buffer<float> dest,
        IntervalCursor cursor) {
    constexpr int capacity = 128;
    float widths[capacity];
    float heights[capacity];
    int indices[capacity];
    for (int start = 0; start < dest.size(); start += capacity) {
        const int count = jmin(capacity, dest.size() - start);
        Buffer<float> slopes(heights, count);
        for (int i = 0; i < count; ++i) {
            if (!cursor.advance(intervals[start + i])) {
                return false;
            }
            const int left = cursor.right - 1;
            indices[i] = left;
            widths[i] = cursor.knots[cursor.right] - cursor.knots[left];
            slopes[i] = waveform.waveY[cursor.right] - waveform.waveY[left];
        }
        Buffer<float> diff(widths, count);
        diff.threshLT(minimumSegmentWidth);
        slopes.div(diff);
        for (int i = 0; i < count; ++i) {
            const int left = indices[i];
            dest[start + i] = (intervals[start + i] - cursor.knots[left]) * slopes[i]
                    + waveform.waveY[left];
        }
    }
    return true;
}

}

void WaveformSampler::sampleAtIntervals(
        const WaveformBuffers& waveform,
        Buffer<float> intervals,
        Buffer<float> dest) {
    jassert(intervals.size() >= dest.size());
    if (dest.empty()) {
        return;
    }

    if (intervals.size() < dest.size() || !hasKnots(waveform)) {
        dest.zero();
        return;
    }

    const auto* knots = waveform.waveX.get();
    const int last = waveform.waveX.size() - 1;
    int right = jlimit(1, last, waveform.zeroIndex);
    while (right > 1 && intervals[0] < knots[right - 1]) {
        --right;
    }

    IntervalCursor cursor { knots, last, right, knots[0] };
    if (waveform.slope.empty() && waveform.diffX.empty() && waveform.area.empty()) {
        if (!sampleKnots(waveform, intervals, dest, cursor)) {
            dest.zero();
        }
        return;
    }
    if (!isSampleable(waveform)) {
        dest.zero();
        return;
    }
    for (int i = 0; i < dest.size(); ++i) {
        const float x = intervals[i];
        if (!cursor.advance(x)) {
            dest.zero();
            return;
        }
        const int left = cursor.right - 1;
        dest[i] = (x - knots[left]) * waveform.slope[left] + waveform.waveY[left];
    }
}

}
