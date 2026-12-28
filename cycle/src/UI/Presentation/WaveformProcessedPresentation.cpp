#include <cmath>
#include <limits>
#include <tuple>

#include "WaveformProcessedPresentation.h"
#include "WaveformPresentation.h"
#include "../../Util/CycleEnums.h"

namespace WaveformProcessedPresentation {

bool State::operator==(const State& other) const {
    return std::tie(viewStage, columnCount, drawWave, drawGrid, meshEnabled, waterfall, mouseOver)
            == std::tie(other.viewStage, other.columnCount, other.drawWave, other.drawGrid,
                    other.meshEnabled, other.waterfall, other.mouseOver);
}

Selection select(float progress, std::size_t columnCount) {
    if (columnCount == 0 || columnCount > std::size_t(std::numeric_limits<int>::max())
            || !std::isfinite(progress) || progress < 0.f || progress > 1.f) {
        return {};
    }
    const int last = static_cast<int>(columnCount) - 1;
    const float index = progress * last;
    const int first = static_cast<int>(index);
    return { first, juce::jmin(last, first + 1), index - first };
}

bool shouldDrawFill(const State& state) {
    return shouldDrawOutline(state) && !state.waterfall && state.drawGrid && state.columnCount >= 2;
}

bool shouldDrawOutline(const State& state) {
    return (state.drawWave || state.viewStage > ViewStages::PreProcessing) && state.columnCount > 0;
}

BufferXY Builder::interpolate(Buffer<float> first, Buffer<float> second, float portion) {
    Buffer<float>& smaller = first.size() < second.size() ? first : second;
    Buffer<float>& larger = first.size() < second.size() ? second : first;
    const int size = smaller.size();
    if (size < 2) {
        return {};
    }

    sampleX.ensureSize(size);
    sampleY.ensureSize(size);
    if (larger.size() >= 2 * smaller.size()) {
        downsample.ensureSize(larger.size());
        auto reduced = downsample.withSize(smaller.size());
        reduced.downsampleFrom(larger);
        larger = reduced;
        counts.downsampledValues += size;
    }

    BufferXY result { sampleX.withSize(size), sampleY.withSize(size) };
    result.x.ramp();
    if (portion == 0.f) {
        first.copyTo(result.y);
    } else {
        result.y.zero().addProduct(first, 1 - portion).addProduct(second, portion);
    }
    result.y.add(0.5f);
    counts.interpolatedValues += size;
    return result;
}

Prepared Builder::prepare(Buffer<float> first, Buffer<float> second, float portion) {
    const auto samples = interpolate(first, second, portion);
    if (samples.empty()) {
        return {};
    }
    alpha.ensureSize(samples.size());
    auto opacity = alpha.withSize(samples.size());
    VecOps::mul(samples.y, 0.25f, opacity);
    opacity.abs().subCRev(0.5f);
    counts.preparedValues += samples.size();
    return { { samples.x.get(), samples.x.get() + samples.size() },
             { samples.y.get(), samples.y.get() + samples.size() },
             { opacity.get(), opacity.get() + opacity.size() } };
}

Frame Builder::project(const Prepared& prepared, const State& state,
                       const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    Frame result;
    const bool fill = shouldDrawFill(state);
    const bool outline = shouldDrawOutline(state);
    const auto size = prepared.x.size();
    if ((!fill && !outline) || size < 2 || size != prepared.y.size() || size != prepared.fillAlpha.size()
            || size > std::size_t(std::numeric_limits<int>::max()) || bounds.width <= 0 || bounds.height <= 0) {
        return result;
    }

    sampleX.ensureSize(static_cast<int>(size));
    sampleY.ensureSize(static_cast<int>(size));
    BufferXY scaled { sampleX.withSize(static_cast<int>(size)), sampleY.withSize(static_cast<int>(size)) };
    VecOps::copy(prepared.x.data(), scaled.x.get(), static_cast<int>(size));
    VecOps::copy(prepared.y.data(), scaled.y.get(), static_cast<int>(size));
    ViewportGeometry::scaleX(scaled.x, bounds, zoom);
    ViewportGeometry::scaleY(scaled.y, bounds, zoom);
    counts.projectedValues += size;

    if (fill) {
        result.fill = projectFill(prepared, state, scaled, bounds, zoom);
    }
    if (outline) {
        projectOutline(state, scaled, result);
    }
    return result;
}

CurvePresentation::Product Builder::projectFill(const Prepared& prepared, const State& state,
        const BufferXY& scaled, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    const auto colour = WaveformPresentation::style().colourA;
    const float opacity = state.drawWave ? 0.2f : state.meshEnabled ? 0.5f : 0.3f;
    const int size = scaled.size();
    alpha.ensureSize(size);
    auto fillAlpha = alpha.withSize(size);
    VecOps::copy(prepared.fillAlpha.data(), fillAlpha.get(), size);
    fillAlpha.mul(opacity);

    CurvePresentation::Product result;
    result.baseY = ViewportGeometry::scaleY(0.5f, bounds, zoom);
    result.baseAlpha = opacity * 0.2f;
    result.positions.reserve(size);
    for (int index = 0; index < size; ++index) {
        result.positions.push_back({ scaled.x[index], scaled.y[index], colour.withAlpha(fillAlpha[index]) });
    }
    return result;
}

void Builder::projectOutline(const State& state, const BufferXY& scaled, Frame& frame) {
    const auto colour = WaveformPresentation::style().colourA;
    frame.outlineColour = colour.withAlpha(!state.drawWave && state.mouseOver ? 0.5f : 1.f);
    frame.outline.reserve(scaled.size());
    for (int index = 0; index < scaled.size(); ++index) {
        frame.outline.emplace_back(scaled.x[index], scaled.y[index]);
    }
}

}
