#include <cmath>
#include <limits>
#include <utility>

#include "WaveformWaterfallPresentation.h"

namespace WaveformWaterfallPresentation {

Builder::Builder(WaveformProcessedPresentation::Builder& interpolation) :
        interpolation (interpolation) {
}

Prepared Builder::prepare(const std::vector<Column>& columns, float progress, float depth) {
    Prepared result;
    if (columns.size() < 2 || columns.size() > std::size_t(std::numeric_limits<int>::max())
            || !std::isfinite(progress) || progress < 0.f || progress > 1.f
            || !std::isfinite(depth) || depth <= 0.f) {
        return result;
    }
    const int columnCount = static_cast<int>(columns.size());
    const float increment = 0.04f * depth;
    const float end = juce::jmin(1.f, progress + depth);
    if (end <= progress || increment <= 0.f || end - increment >= end) {
        return result;
    }
    float cume = end;
    int columnIndex = int(end * (columnCount - 1));

    while (cume > progress) {
        const float alpha = 1.1f - (cume - progress) / (end - progress);
        while (columnIndex > 0 && columns[columnIndex - 1].x > cume) {
            --columnIndex;
        }
        const int first = juce::jmax(0, columnIndex - 1);
        const float difference = columns[columnIndex].x - columns[first].x;
        const float offset = juce::jmax(0.f, cume) - columns[first].x;
        if (difference != 0.f && std::isfinite(difference) && std::isfinite(offset)) {
            const float portion = offset / difference;
            if (std::isfinite(portion)) {
                const auto samples = interpolation.interpolate(columns[first], columns[columnIndex], portion);
                if (!samples.empty()) {
                    result.traces.push_back({ { samples.x.get(), samples.x.get() + samples.size() },
                                              { samples.y.get(), samples.y.get() + samples.size() }, alpha });
                    ++counts.tracesPrepared;
                    counts.preparedValues += samples.size();
                }
            }
        }
        cume -= increment;
    }
    return result;
}

Frame Builder::project(const Prepared& prepared, const State& state,
                       const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    Frame result;
    if (bounds.width <= 0 || bounds.height <= 0 || !ViewportGeometry::isValidZoom(zoom)) {
        return result;
    }
    const float alphaScale = !state.drawWave && state.mouseOver ? 0.2f : 0.4f;
    result.traces.reserve(prepared.traces.size());
    for (const auto& trace : prepared.traces) {
        if (trace.x.size() < 2 || trace.x.size() != trace.y.size()
                || trace.x.size() > std::size_t(std::numeric_limits<int>::max())) {
            continue;
        }
        const int size = static_cast<int>(trace.x.size());
        sampleX.ensureSize(size);
        sampleY.ensureSize(size);
        BufferXY scaled { sampleX.withSize(size), sampleY.withSize(size) };
        VecOps::copy(trace.x.data(), scaled.x.get(), size);
        VecOps::copy(trace.y.data(), scaled.y.get(), size);
        ViewportGeometry::scaleX(scaled.x, bounds, zoom);
        ViewportGeometry::scaleY(scaled.y, bounds, zoom);
        Stroke stroke;
        stroke.colour = Color(0.45f, 0.5f, 0.75f, alphaScale * trace.alpha);
        stroke.points.reserve(size);
        for (int index = 0; index < size; ++index) {
            stroke.points.emplace_back(scaled.x[index], scaled.y[index]);
        }
        result.traces.push_back(std::move(stroke));
        counts.projectedValues += size;
    }
    return result;
}

}
