#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "../../UI/Presentation/WaveformWaterfallPresentation.h"

namespace {

namespace Presentation = WaveformWaterfallPresentation;

struct ColumnGrid {
    ColumnGrid(bool ragged, bool uneven) {
        const std::array<int, 9> sizes { 32, 64, 32, 128, 32, 64, 128, 32, 64 };
        const std::array<float, 9> positions { 0.f, 0.037f, 0.125f, 0.2f, 0.5f, 0.6f, 0.77f, 0.91f, 1.f };
        for (std::size_t column = 0; column < sizes.size(); ++column) {
            samples.emplace_back(ragged ? sizes[column] : 64);
            auto& values = samples.back();
            for (std::size_t index = 0; index < values.size(); ++index) {
                values[index] = float(int((column * 17 + index * 31) % 127) - 63) / 61.f;
            }
            columns.emplace_back(values.data(), int(values.size()), uneven ? positions[column] : float(column) / 8.f, 53);
        }
    }

    std::vector<std::vector<float>> samples;
    std::vector<Column> columns;
};

// Frozen Waveform2D::drawHistory from 23057605. It borrows the separately proven
// original initXYArrays interpolation, with independent selection/stepping state.
Presentation::Prepared originalHistory(const std::vector<Column>& columns, float progress, float width) {
    WaveformProcessedPresentation::Builder interpolation;
    Presentation::Prepared result;
    const int numCols = int(columns.size());
    const float xInc = 0.04f * width;
    const float end = juce::jmin(1.f, progress + width);
    float cume = end;
    int columnIndex = int(end * (numCols - 1));
    while (cume > progress) {
        const float alpha = 1.1f - (cume - progress) / (end - progress);
        while (columnIndex > 0 && columns[columnIndex - 1].x > cume) {
            --columnIndex;
        }
        const int firstCol = juce::jmax(0, columnIndex - 1);
        const float diffX = juce::jmax(0.f, cume) - columns[firstCol].x;
        const float diffCol = columns[columnIndex].x - columns[firstCol].x;
        REQUIRE(diffCol != 0.f);
        const float portion = diffX / diffCol;
        const auto xy = interpolation.interpolate(columns[firstCol], columns[columnIndex], portion);
        result.traces.push_back({ { xy.x.get(), xy.x.get() + xy.size() },
                                  { xy.y.get(), xy.y.get() + xy.size() }, alpha });
        cume -= xInc;
    }
    return result;
}

Presentation::Frame originalProjection(const Presentation::Prepared& prepared, Presentation::State state,
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    Presentation::Frame result;
    const bool reduceAlpha = state.drawWave == false && state.mouseOver;
    const float alphaScale = reduceAlpha ? 0.2f : 0.4f;
    for (const auto& trace : prepared.traces) {
        ScopedAlloc<float> x(int(trace.x.size()));
        ScopedAlloc<float> y(int(trace.y.size()));
        VecOps::copy(trace.x.data(), x.get(), int(trace.x.size()));
        VecOps::copy(trace.y.data(), y.get(), int(trace.y.size()));
        // Original CommonGL::drawLineStrip(..., false, true) delegates both
        // transforms to these same Panel/ViewportGeometry buffer operations.
        ViewportGeometry::scaleX(x, bounds, zoom);
        ViewportGeometry::scaleY(y, bounds, zoom);
        Presentation::Stroke stroke;
        stroke.colour = Color(0.45f, 0.5f, 0.75f, alphaScale * trace.alpha);
        for (int index = 0; index < x.size(); ++index) {
            stroke.points.emplace_back(x[index], y[index]);
        }
        result.traces.push_back(std::move(stroke));
    }
    return result;
}

void requireSameValues(const std::vector<float>& actual, const std::vector<float>& expected) {
    REQUIRE(actual.size() == expected.size());
    const auto difference = std::mismatch(actual.begin(), actual.end(), expected.begin());
    if (difference.first != actual.end()) {
        CAPTURE(std::distance(actual.begin(), difference.first), *difference.first, *difference.second);
        REQUIRE(*difference.first == *difference.second);
    }
}

void requireSamePrepared(const Presentation::Prepared& actual, const Presentation::Prepared& expected) {
    REQUIRE(actual.traces.size() == expected.traces.size());
    for (std::size_t index = 0; index < actual.traces.size(); ++index) {
        CAPTURE(index);
        REQUIRE(actual.traces[index].alpha == expected.traces[index].alpha);
        requireSameValues(actual.traces[index].x, expected.traces[index].x);
        requireSameValues(actual.traces[index].y, expected.traces[index].y);
    }
}

void requireSameFrame(const Presentation::Frame& actual, const Presentation::Frame& expected) {
    REQUIRE(actual.lineWidth == 1.f);
    REQUIRE(actual.smoothing);
    REQUIRE(actual.traces.size() == expected.traces.size());
    for (std::size_t index = 0; index < actual.traces.size(); ++index) {
        CAPTURE(index);
        const auto& points = actual.traces[index].points;
        const auto& original = expected.traces[index].points;
        REQUIRE(actual.traces[index].colour == expected.traces[index].colour);
        REQUIRE(points.size() == original.size());
        const auto difference = std::mismatch(points.begin(), points.end(), original.begin());
        if (difference.first != points.end()) {
            CAPTURE(std::distance(points.begin(), difference.first));
            REQUIRE(difference.first->x == difference.second->x);
            REQUIRE(difference.first->y == difference.second->y);
        }
    }
}

}

TEST_CASE("Waterfall preserves the original column-x selection float stepping ragged interpolation and viewport stream",
          "[cycle][waveform-waterfall][presentation][parity]") {
    for (const bool ragged : { false, true }) {
        for (const bool uneven : { false, true }) {
            ColumnGrid grid(ragged, uneven);
            WaveformProcessedPresentation::Builder interpolation;
            Presentation::Builder builder(interpolation);
            for (const float progress : { 0.f, 0.4f, 0.9f }) {
                for (const float depth : { 0.35f, 1.f }) {
                    CAPTURE(ragged, uneven, progress, depth);
                    const auto expected = originalHistory(grid.columns, progress, depth);
                    const auto prepared = builder.prepare(grid.columns, progress, depth);
                    REQUIRE_FALSE(prepared.traces.empty());
                    requireSamePrepared(prepared, expected);
                    for (const ZoomRect zoom : { ZoomRect(), ZoomRect(0.13f, 0.17f, 0.43f, 0.64f) }) {
                        for (const bool drawWave : { false, true }) {
                            for (const bool mouseOver : { false, true }) {
                                const Presentation::State state { drawWave, mouseOver };
                                const ViewportGeometry::Bounds bounds { 997, 321, 3, 5, 2 };
                                requireSameFrame(builder.project(prepared, state, bounds, zoom),
                                        originalProjection(expected, state, bounds, zoom));
                            }
                        }
                    }
                }
            }
            REQUIRE(interpolation.work().preparedValues == 0);
        }
    }
}

TEST_CASE("Waterfall navigation and hover reuse owning world traces without interpolation or fill preparation",
          "[cycle][waveform-waterfall][presentation][ownership][complexity]") {
    ColumnGrid grid(true, true);
    WaveformProcessedPresentation::Builder interpolation;
    Presentation::Builder builder(interpolation);
    const auto prepared = builder.prepare(grid.columns, 0.4f, 0.35f);
    const auto frozen = prepared;
    const auto numeric = interpolation.work();
    const auto work = builder.work();
    for (auto& column : grid.samples) {
        std::fill(column.begin(), column.end(), 99.f);
    }
    grid.columns.clear();
    grid.samples.clear();
    for (const auto zoom : { ZoomRect(), ZoomRect(0.2f, 0.3f, 0.4f, 0.5f) }) {
        for (const bool hovered : { false, true }) {
            const auto frame = builder.project(prepared, { false, hovered }, { 413, 211 }, zoom);
            requireSameFrame(frame, originalProjection(frozen, { false, hovered }, { 413, 211 }, zoom));
        }
    }
    requireSamePrepared(prepared, frozen);
    REQUIRE(interpolation.work().interpolatedValues == numeric.interpolatedValues);
    REQUIRE(interpolation.work().downsampledValues == numeric.downsampledValues);
    REQUIRE(interpolation.work().preparedValues == numeric.preparedValues);
    REQUIRE(interpolation.work().preparedValues == 0);
    REQUIRE(builder.work().tracesPrepared == work.tracesPrepared);
    REQUIRE(builder.work().preparedValues == work.preparedValues);
    REQUIRE(builder.work().projectedValues > work.projectedValues);
}

TEST_CASE("Waterfall explicitly omits undefined empty zero-depth and nonprogressing float intervals",
          "[cycle][waveform-waterfall][presentation][degenerate]") {
    ColumnGrid grid(false, false);
    WaveformProcessedPresentation::Builder interpolation;
    Presentation::Builder builder(interpolation);
    REQUIRE(builder.prepare({}, 0.f, 1.f).traces.empty());
    REQUIRE(builder.prepare({ grid.columns.front() }, 0.f, 1.f).traces.empty());
    for (const float depth : { 0.f, -1.f, std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::infinity(), std::numeric_limits<float>::denorm_min() }) {
        REQUIRE(builder.prepare(grid.columns, 0.5f, depth).traces.empty());
    }
    for (const float progress : { -1.f, 1.f, 2.f, std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::infinity() }) {
        REQUIRE(builder.prepare(grid.columns, progress, 0.35f).traces.empty());
    }
    for (auto& column : grid.columns) {
        column.x = 0.f;
    }
    REQUIRE(builder.prepare(grid.columns, 0.f, 1.f).traces.empty());
    for (auto& column : grid.columns) {
        column.x = std::numeric_limits<float>::quiet_NaN();
    }
    REQUIRE(builder.prepare(grid.columns, 0.f, 1.f).traces.empty());
    REQUIRE(builder.work().tracesPrepared == 0);
    REQUIRE(interpolation.work().interpolatedValues == 0);
}
