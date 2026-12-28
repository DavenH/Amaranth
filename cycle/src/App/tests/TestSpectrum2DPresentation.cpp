#include <cmath>
#include <cstring>
#include <type_traits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/Spectrum2DPresentation.h>
#include <Util/Arithmetic.h>
#include <Util/NumberUtils.h>

#include "../../UI/Layout/CycleLayout.h"

namespace {
namespace P = Spectrum2DPresentation;

P::Prepared prepared() {
    P::Prepared result;
    const std::vector<float> pixels { 0, 12, 24, 36, 44, 51, 57, 62, 66, 69, 71, 72.5f, 73.5f, 74 };
    for (const float x : pixels) {
        result.harmonicRamp.push_back(x / 100);
        result.column.push_back(0.8f);
    }
    result.currentHarmonicRamp = result.harmonicRamp;
    result.selectedMidiKey = 60;
    result.currentMidiKey = 60;
    return result;
}

P::ScaleAtlas atlas(const P::Prepared& source) {
    return P::scaleAtlas(source, {}, [](const juce::String&) { return P::TextExtent { 13.75f, 7.4f }; });
}

// Frozen from the original Spectrum2D::drawPartials at 5cbc3967. This oracle
// intentionally retains scalar decisions/expression order, independently of
// the new builder, and records graphics calls instead of hosting an old panel.
P::Frame originalPartials(const P::Prepared& source, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    P::Frame frame;
    const int count = int(std::min(source.column.size(), source.harmonicRamp.size()));
    ScopedAlloc<float> x(count);
    ScopedAlloc<float> y(count);
    Buffer<float>(const_cast<float*>(source.harmonicRamp.data()), count).copyTo(x);
    Buffer<float>(const_cast<float*>(source.column.data()), count).copyTo(y);
    y.mul(0.995f);
    ViewportGeometry::scaleX(x, bounds, zoom);
    ViewportGeometry::scaleY(y, bounds, zoom);
    int start = 0;
    while (source.harmonicRamp[size_t(start)] < zoom.x) {
        ++start;
    }
    if (start > 0) {
        --start;
    }
    int end = count - 1;
    while (source.harmonicRamp[size_t(end)] > zoom.w + zoom.x && end > 0) {
        --end;
    }
    end = juce::jmin(count - 1, end + 1);
    int one = end;
    while (one > 1 && x[one] - x[one - 1] < 2) {
        --one;
    }
    if (one <= 2) {
        return frame;
    }
    int three = one;
    while (three > 1 && x[three] - x[three - 1] < 4) {
        --three;
    }
    int six = three;
    while (six > 1 && x[six] - x[six - 1] < 7) {
        --six;
    }
    start = juce::jlimit(0, end, start);
    const Color light(0.6f, 0.6f, 0.65f, 0.35f);
    const Color dark = light.withAlpha(0.15f);
    const Color outline(0.75f, 0.75f, 0.85f, 0.35f);
    const float base = ViewportGeometry::scaleY(source.magnitude ? 0.f : 0.5f, bounds, zoom);
    int i = start;
    for (; i < six; ++i) {
        const float dx = (x[i + 1] - x[i]) - 2;
        frame.beforeTail.emplace_back(P::Fill { x[i], y[i], x[i] + dx, base, light, dark });
    }
    for (; i < one; ++i) {
        const float left = x[i] - 1;
        const float dx = x[i + 1] - x[i];
        frame.beforeTail.emplace_back(P::Fill { left, y[i], left + dx, base, light, dark });
    }
    frame.denseTail.baseY = base;
    frame.denseTail.baseAlpha = 0.15f;
    for (; i <= end; ++i) {
        frame.denseTail.positions.push_back({ x[i] - 1, y[i], light });
    }
    const auto record = [&](float x1, float y1, float x2, float y2, Color colour) {
        frame.afterTail.push_back({ x1, y1, x2, y2, colour, colour });
    };
    for (i = start; i < six; ++i) {
        const float dx = (x[i + 1] - x[i]) - 2;
        const float top = int(y[i]) + 1;
        record(x[i], top, x[i] + dx, top, outline);
    }
    for (; i < three; ++i) {
        const float dx = (x[i + 1] - x[i]) - 2;
        const float top = int(y[i]) + 1;
        float alpha = (three - i) / float(three - six);
        alpha *= alpha;
        record(x[i], top, x[i] + dx, top, outline.withAlpha(alpha * 0.4f));
    }
    for (i = start; i < six; ++i) {
        const float dx = x[i + 1] - x[i] - 2;
        const float top = int(y[i]) + 1;
        record(x[i], base, x[i], top, outline);
        record(x[i] + dx, base, x[i] + dx, top, outline);
    }
    for (; i < three; ++i) {
        float alpha = (three - i) / float(three - six);
        alpha *= alpha;
        const float dx = (x[i + 1] - x[i]) - 1;
        const float top = int(y[i]) + 1;
        record(x[i], top, x[i], base, outline.withAlpha(alpha * 0.4f));
        record(x[i] + dx - 1, top, x[i] + dx - 1, base, outline.withAlpha(alpha * 0.4f));
        record(x[i] + dx, base, x[i] + dx, float(juce::jmin(int(top), int(y[i + 1]) + 1)), Color(0.1f).withAlpha(alpha));
    }
    return frame;
}

void equalColour(const Color& a, const Color& b) {
    for (int component = 0; component < 4; ++component) {
        REQUIRE(a.v[component] == Catch::Approx(b.v[component]).margin(0.0000001f));
    }
}

void equalPartials(const P::Frame& actual, const P::Frame& expected) {
    REQUIRE(actual.beforeTail.size() == expected.beforeTail.size());
    for (size_t index = 0; index < actual.beforeTail.size(); ++index) {
        const auto& a = std::get<P::Fill>(actual.beforeTail[index]);
        const auto& b = std::get<P::Fill>(expected.beforeTail[index]);
        REQUIRE(std::memcmp(&a.x1, &b.x1, sizeof(float) * 4) == 0);
        equalColour(a.first, b.first);
        equalColour(a.second, b.second);
    }
    REQUIRE(actual.denseTail.positions.size() == expected.denseTail.positions.size());
    REQUIRE(actual.denseTail.baseY == expected.denseTail.baseY);
    REQUIRE(actual.denseTail.baseAlpha == expected.denseTail.baseAlpha);
    for (size_t index = 0; index < actual.denseTail.positions.size(); ++index) {
        REQUIRE(actual.denseTail.positions[index].x == expected.denseTail.positions[index].x);
        REQUIRE(actual.denseTail.positions[index].y == expected.denseTail.positions[index].y);
        equalColour(actual.denseTail.positions[index].c, expected.denseTail.positions[index].c);
    }
    REQUIRE(actual.afterTail.size() == expected.afterTail.size());
    for (size_t index = 0; index < actual.afterTail.size(); ++index) {
        const auto& a = actual.afterTail[index];
        const auto& b = expected.afterTail[index];
        REQUIRE(std::memcmp(&a.x1, &b.x1, sizeof(float) * 4) == 0);
        equalColour(a.first, b.first);
        equalColour(a.second, b.second);
    }
}
}

TEST_CASE("Spectrum2D retains original production bounds padding initial zoom and decibel ladder",
          "[spectrum2d][presentation][geometry]") {
    const auto recipe = P::viewport(0.05f);
    REQUIRE(recipe.paddingLeft == ViewportPresentation::defaultPanelPadding);
    REQUIRE(recipe.paddingRight == 0);
    REQUIRE(recipe.verticalPadding == 0);
    REQUIRE(recipe.initialZoom.x == 0.05f);
    REQUIRE(recipe.initialZoom.w == 0.95f);
    REQUIRE(recipe.initialZoom.xMinimum == -0.05f);
    REQUIRE(recipe.initialZoom.xMaximum == 1.05f);
    REQUIRE_FALSE(recipe.zoomAnchors.top);
    REQUIRE(recipe.haveHorizontalScrollbar);
    REQUIRE(recipe.haveVerticalScrollbar);
    const auto layout = CycleLayout::evaluate(1920, 1016);
    const auto bounds = *layout.leaves[size_t(CycleLayout::Leaf::spectrum2D)];
    REQUIRE(bounds.x == 583);
    REQUIRE(bounds.y == 216);
    REQUIRE(bounds.width == 997);
    REQUIRE(bounds.height == 290);
    const auto plot = ViewportPresentation::layout(bounds.width, bounds.height);
    REQUIRE(plot.plot == juce::Rectangle<int>(0, 0, 989, 282));
    ScopedAlloc<float> original(24);
    double level = 1;
    for (auto& value : original) {
        value = float(level *= 0.5);
    }
    Arithmetic::applyLogMapping(original, 500);
    const auto levels = P::decibelLevels(500);
    REQUIRE(std::memcmp(levels.data(), original.get(), levels.size() * sizeof(float)) == 0);
}

TEST_CASE("Spectrum2D adaptive bars and dense tail preserve the frozen original 2 4 7 pixel recipe",
          "[spectrum2d][presentation][parity]") {
    P::Builder builder;
    for (const bool magnitude : { false, true }) {
        for (const float width : { 99.999f, 100.f, 100.001f, 213.f, 992.f }) {
            auto source = prepared();
            source.magnitude = magnitude;
            const ViewportGeometry::Bounds bounds { int(width * 1000), 282 };
            ZoomRect zoom;
            zoom.w = 1000;
            zoom.xMaximum = 1000;
            const auto actual = builder.project(source, bounds, zoom, atlas(source));
            equalPartials(actual, originalPartials(source, bounds, zoom));
        }
    }
    const auto source = prepared();
    const auto frame = builder.project(source, { 100, 100 }, {}, atlas(source));
    REQUIRE(frame.beforeTail.size() == 10);
    REQUIRE(frame.denseTail.positions.size() == 4);
    REQUIRE(std::get<P::Fill>(frame.beforeTail[4]).x1 == 44.f);
    REQUIRE(std::get<P::Fill>(frame.beforeTail[5]).x1 == 50.f);
    REQUIRE(frame.denseTail.positions.front().x == 70.f);
    REQUIRE(frame.afterTail[5].first.alpha() == 0.4f);
}

TEST_CASE("Spectrum2D projection retains zoom guards baselines and original supplied harmonic highlight",
          "[spectrum2d][presentation][zoom][highlight]") {
    auto source = prepared();
    P::Builder builder;
    ZoomRect zoom;
    zoom.x = 0.3f;
    zoom.w = 0.42f;
    zoom.y = 0.1f;
    zoom.h = 0.6f;
    const ViewportGeometry::Bounds bounds { 992, 282, 3, 0, 0 };
    equalPartials(builder.project(source, bounds, zoom, atlas(source)), originalPartials(source, bounds, zoom));
    P::State state { true, 0 };
    const auto frame = builder.project(source, { 100, 100 }, {}, atlas(source), state);
    REQUIRE(std::get<P::Fill>(frame.beforeTail[0]).first == Color(0.3f, 0.4f, 0.7f, 0.15f));
    REQUIRE(std::get<P::Line>(frame.beforeTail[1]).x1 == 1.f);
    REQUIRE(std::get<P::Line>(frame.beforeTail[2]).x1 == 10.f);
    REQUIRE(frame.threshold.y1 == 50.f);
    REQUIRE(frame.denseTail.baseY == 100.f);
    source.column.resize(10);
    state.closestHarmonic = 9;
    const auto shortColumn = builder.project(source, { 100, 100 }, {}, atlas(source), state);
    REQUIRE(std::get<P::Line>(shortColumn.beforeTail[2]).x1 == 69.f);
    source.column.resize(source.harmonicRamp.size(), 0.8f);
    source.magnitude = false;
    REQUIRE(builder.project(source, { 100, 100 }, {}, atlas(source)).denseTail.baseY == 50.f);
    zoom.x = 1.2f;
    zoom.w = 0.1f;
    builder.project(source, bounds, zoom, atlas(source));
}

TEST_CASE("Spectrum2D phase grid retains downsampling alternating reflection and nonlinear Buffer projection",
          "[spectrum2d][presentation][phase]") {
    auto source = prepared();
    source.magnitude = false;
    source.phaseScale = 2;
    source.harmonicRamp.resize(17);
    Buffer<float>(source.harmonicRamp.data(), 17).ramp(0.f, 1.f / 16);
    P::Builder builder;
    const auto frame = builder.project(source, { 100, 100 }, {}, atlas(source));
    REQUIRE(frame.background.size() == 1 + 4 + 2 * 16);
    const auto& first = std::get<P::LineStrip>(frame.background[5]);
    const auto& reflected = std::get<P::LineStrip>(frame.background[6]);
    REQUIRE(first.points.size() == 4);
    REQUIRE(first.points[0].x == 0.f);
    REQUIRE(first.points[1].x == 25.f);
    REQUIRE(first.points[0].y == 25.f);
    REQUIRE(reflected.points[0].y == 75.f);
    REQUIRE(first.colour == Color(0.09f));
    REQUIRE(std::get<P::LineStrip>(frame.background[19]).colour == Color(0.12f));
    REQUIRE(frame.labels.empty());
    REQUIRE(frame.work.phaseValuesProjected == 128);
    source.harmonicRamp.resize(4);
    Buffer<float>(source.harmonicRamp.data(), 4).ramp();
    const auto highKey = builder.project(source, { 100, 100 }, {}, atlas(source));
    REQUIRE(highKey.background.size() == 10);
    REQUIRE(highKey.work.phaseValuesProjected == 8);
}

TEST_CASE("Spectrum2D scale strings gutters selected current keys placement and one-sided culling remain original",
          "[spectrum2d][presentation][scales]") {
    auto source = prepared();
    source.currentHarmonicRamp.resize(4096);
    const auto scales = atlas(source);
    REQUIRE(scales.brightness == 0.45f);
    REQUIRE(scales.scales[0].text == "0");
    REQUIRE(scales.scales[1].text == "-6");
    REQUIRE(scales.scales[24].text == "2");
    REQUIRE(scales.scales[25].text == "4");
    REQUIRE(scales.scales.back().text == "2k");
    REQUIRE(scales.scales[0].atlasBounds == juce::Rectangle<float>(0, 0, 14, 7.4f));
    REQUIRE(scales.scales[1].atlasBounds.getX() == 16.f);
    P::Builder builder;
    const auto frame = builder.project(source, { 100, 100 }, {}, scales);
    const auto harmonic = std::find_if(frame.labels.begin(), frame.labels.end(), [](const auto& label) { return label.scaleIndex == 24; });
    REQUIRE(harmonic != frame.labels.end());
    REQUIRE(harmonic->bounds.getX() == 8.f);
    REQUIRE(harmonic->bounds.getY() == 1.5f);
    REQUIRE(harmonic->inkBaseline == juce::Point<float>(9, 8.5f));
    for (const auto& label : frame.labels) {
        if (label.scaleIndex < 24) {
            REQUIRE(label.bounds.getX() == 84.f);
            REQUIRE(label.bounds.getY() < 90.f);
        }
    }
    source.selectedMidiKey = -1;
    const auto noHarmonics = builder.project(source, { 100, 100 }, {}, scales);
    for (const auto& label : noHarmonics.labels) {
        REQUIRE(label.scaleIndex < 24);
    }
    ZoomRect zoom;
    zoom.y = 0.8f;
    zoom.h = 0.2f;
    REQUIRE(builder.project(source, { 100, 100 }, zoom, scales).labels.front().bounds.getY() < 0);

    const auto largeAtlas = P::scaleAtlas(source, {}, [](const juce::String&) { return P::TextExtent { 120.f, 20.f }; });
    const auto clipped = builder.project(source, { 100, 100 }, {}, largeAtlas);
    REQUIRE(clipped.labels.front().clipBounds.getHeight() == 16.f);
    for (const auto& label : clipped.labels) {
        REQUIRE(label.clipBounds.getWidth() <= label.bounds.getWidth());
        if (label.atlasBounds.getX() >= 1024) {
            REQUIRE(label.clipBounds.isEmpty());
        }
    }
}

TEST_CASE("Spectrum2D reused scratch does not publish stale rows after a smaller selected column",
          "[spectrum2d][presentation][complexity][lifecycle]") {
    P::Builder reused;
    auto source = prepared();
    for (const int count : { 4096, 64, 128, 17, 14 }) {
        source.harmonicRamp.resize(count);
        source.column.resize(count, 0.6f);
        Buffer<float>(source.harmonicRamp.data(), count).ramp();
        source.magnitude = count % 2 == 0;
        const auto actual = reused.project(source, { 992, 282 }, {}, atlas(source));
        P::Builder fresh;
        const auto expected = fresh.project(source, { 992, 282 }, {}, atlas(source));
        REQUIRE(actual.background.size() == expected.background.size());
        equalPartials(actual, expected);
        REQUIRE(actual.work.harmonicValuesProjected == size_t(2 * count));
        REQUIRE(actual.work.columnValuesProjected == size_t(count));
    }
}
