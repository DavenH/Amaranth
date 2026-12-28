#include <array>
#include <limits>

#include <catch2/catch_test_macros.hpp>

#include <Array/ScopedAlloc.h>
#include <UI/Presentation/ViewportGeometry.h>
#include <Util/CycleEnums.h>

#include "../../UI/Presentation/WaveformProcessedPresentation.h"

namespace {

namespace Presentation = WaveformProcessedPresentation;

// Frozen numeric sequence from Waveform2D at 98393362, before the extraction.
// Independent scratch and original operation order expose alignment/rounding drift.
struct Original {
    BufferXY interpolate(Buffer<float> one, Buffer<float> two, float portion) {
        Buffer<float>& smaller = one.size() < two.size() ? one : two;
        Buffer<float>& larger = one.size() < two.size() ? two : one;
        const int size = smaller.size();
        if (size < 2) {
            return {};
        }
        x.ensureSize(size);
        y.ensureSize(size);
        if (larger.size() >= 2 * smaller.size()) {
            downsample.ensureSize(larger.size());
            auto reduced = downsample.withSize(smaller.size());
            reduced.downsampleFrom(larger);
            larger = reduced;
        }
        auto outputX = x.withSize(size);
        auto outputY = y.withSize(size);
        outputX.ramp();
        if (portion == 0.f) {
            one.copyTo(outputY);
        } else {
            outputY.zero().addProduct(one, 1 - portion).addProduct(two, portion);
        }
        outputY.add(0.5f);
        return { outputX, outputY };
    }

    CurvePresentation::Product fill(BufferXY samples, float opacity,
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
        alpha.ensureSize(samples.size());
        auto a = alpha.withSize(samples.size());
        VecOps::mul(samples.y, 0.25f, a);
        a.abs().subCRev(0.5f).mul(opacity);
        ViewportGeometry::scaleX(samples.x, bounds, zoom);
        ViewportGeometry::scaleY(samples.y, bounds, zoom);

        CurvePresentation::Product result;
        result.baseY = ViewportGeometry::scaleY(0.5f, bounds, zoom);
        result.baseAlpha = opacity * 0.2f;
        for (int index = 0; index < samples.size(); ++index) {
            result.positions.push_back({ samples.x[index], samples.y[index], Color(0.8f, 0.8f, 0.9f, a[index]) });
        }
        return result;
    }

    ScopedAlloc<float> x;
    ScopedAlloc<float> y;
    ScopedAlloc<float> alpha;
    ScopedAlloc<float> downsample;
};

void requireSameFill(const CurvePresentation::Product& actual, const CurvePresentation::Product& expected) {
    REQUIRE(actual.baseY == expected.baseY);
    REQUIRE(actual.baseAlpha == expected.baseAlpha);
    REQUIRE(actual.positions.size() == expected.positions.size());
    for (std::size_t index = 0; index < actual.positions.size(); ++index) {
        CAPTURE(index);
        REQUIRE(actual.positions[index].x == expected.positions[index].x);
        REQUIRE(actual.positions[index].y == expected.positions[index].y);
        REQUIRE(actual.positions[index].c == expected.positions[index].c);
    }
}

}

TEST_CASE("Processed waveform selection preserves the original adjacent rows and endpoint",
          "[cycle][waveform-processed][presentation][selection]") {
    struct Case {
        float progress;
        std::size_t count;
        int first;
        int second;
        float portion;
    };
    const Case cases[] {
        { 0.f, 0, -1, -1, 0.f }, { 0.f, 1, 0, 0, 0.f }, { 1.f, 1, 0, 0, 0.f },
        { 0.f, 5, 0, 1, 0.f }, { 0.375f, 5, 1, 2, 0.5f }, { 1.f, 5, 4, 4, 0.f },
        { 0.4f, 493, 196, 197, 0.8000030517578125f },
        { 0.9f, 493, 442, 443, 0.79998779296875f }
    };
    for (const auto& example : cases) {
        CAPTURE(example.progress, example.count);
        const auto actual = Presentation::select(example.progress, example.count);
        REQUIRE(actual.first == example.first);
        REQUIRE(actual.second == example.second);
        REQUIRE(actual.portion == example.portion);
    }
    REQUIRE(Presentation::select(std::numeric_limits<float>::quiet_NaN(), 10).first == -1);
}

TEST_CASE("Processed waveform interpolation and projection preserve the frozen C1 stream",
          "[cycle][waveform-processed][presentation][parity]") {
    ScopedAlloc<float> firstStorage(512);
    ScopedAlloc<float> secondStorage(512);
    for (int index = 0; index < 512; ++index) {
        firstStorage[index] = float((index * 31) % 127 - 63) / 61.f;
        secondStorage[index] = float((index * 13) % 113 - 56) / 59.f;
    }
    Presentation::Builder builder;
    Original original;
    const std::array<std::pair<int, int>, 6> sizes {{ { 32, 32 }, { 32, 64 }, { 64, 32 },
            { 32, 128 }, { 511, 512 }, { 512, 511 } }};
    const ViewportGeometry::Bounds bounds { 997, 321, 0, 0, 0 };
    for (const auto& [firstSize, secondSize] : sizes) {
        for (const float portion : { 0.f, 0.23f, 0.5f, 0.91f, 1.f }) {
            CAPTURE(firstSize, secondSize, portion);
            const auto first = firstStorage.withSize(firstSize);
            const auto second = secondStorage.withSize(secondSize);
            const auto prepared = builder.prepare(first, second, portion);
            const auto expected = original.interpolate(first, second, portion);
            REQUIRE(prepared.x == std::vector<float>(expected.x.get(), expected.x.get() + expected.size()));
            REQUIRE(prepared.y == std::vector<float>(expected.y.get(), expected.y.get() + expected.size()));
            for (const bool enabled : { false, true }) {
                for (const bool drawWave : { false, true }) {
                    Presentation::State state { ViewStages::PostFX, 8, drawWave, true, enabled, false, false };
                    for (const ZoomRect zoom : { ZoomRect(), ZoomRect(0.13f, 0.17f, 0.43f, 0.64f) }) {
                        const auto actual = builder.project(prepared, state, bounds, zoom);
                        const float opacity = drawWave ? 0.2f : enabled ? 0.5f : 0.3f;
                        requireSameFill(actual.fill, original.fill(original.interpolate(first, second, portion),
                                opacity, bounds, zoom));
                        REQUIRE(actual.outline.size() == actual.fill.positions.size());
                        REQUIRE(actual.outlineColour == Color(0.8f, 0.8f, 0.9f, 1.f));
                        for (std::size_t index = 0; index < actual.outline.size(); ++index) {
                            REQUIRE(actual.outline[index].x == actual.fill.positions[index].x);
                            REQUIRE(actual.outline[index].y == actual.fill.positions[index].y);
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("Processed waveform visibility preserves fill outline waterfall and hover distinctions",
          "[cycle][waveform-processed][presentation][visibility]") {
    float first[] { -1.f, 0.f, 1.f };
    float second[] { 1.f, 0.f, -1.f };
    Presentation::Builder builder;
    const auto prepared = builder.prepare({ first, 3 }, { second, 3 }, 0.25f);
    const auto before = builder.work();
    for (int stage = ViewStages::PreProcessing; stage <= ViewStages::PostFX; ++stage) {
        for (const bool drawWave : { false, true }) {
            for (const bool grid : { false, true }) {
                for (const bool waterfall : { false, true }) {
                    for (const std::size_t count : { 0, 1, 2 }) {
                        Presentation::State state { stage, count, drawWave, grid, true, waterfall, true };
                        const auto frame = builder.project(prepared, state, { 200, 100 }, {});
                        const bool active = (drawWave || stage > ViewStages::PreProcessing) && count > 0;
                        REQUIRE(frame.outline.empty() == !active);
                        REQUIRE(frame.fill.positions.empty() == !(active && grid && !waterfall && count >= 2));
                        if (active) {
                            REQUIRE(frame.outlineColour.alpha() == (drawWave ? 1.f : 0.5f));
                        }
                    }
                }
            }
        }
    }
    REQUIRE(builder.work().interpolatedValues == before.interpolatedValues);
    REQUIRE(builder.work().downsampledValues == before.downsampledValues);
    REQUIRE(builder.work().preparedValues == before.preparedValues);
    REQUIRE(prepared.y == std::vector<float> { 0.f, 0.5f, 1.f });
}
