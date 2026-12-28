#include <array>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Support/ViewportOutlineRecipeOracle.h"
#include "UI/Panels/GLPanelRenderer.h"
#include "UI/Panels/Panel2D.h"
#include "UI/Presentation/ViewportPresentation.h"

namespace {

using Catch::Approx;
using ViewportPresentation::background;

struct ViewportGridFixture {
    alignas(64) std::array<float, ViewportGeometry::maxMajorLines> xMajor {};
    alignas(64) std::array<float, ViewportGeometry::maxMinorLines + 1> xMinor {};
    alignas(64) std::array<float, ViewportGeometry::maxMajorLines> yMajor {};
    alignas(64) std::array<float, ViewportGeometry::maxMinorLines> yMinor {};
    Buffer<float> verticalMajor { xMajor.data(), 0 };
    Buffer<float> verticalMinor { xMinor.data(), 0 };
    Buffer<float> horizontalMajor { yMajor.data(), 0 };
    Buffer<float> horizontalMinor { yMinor.data(), 0 };

    ViewportGeometry::GridBuffers views() {
        return { verticalMajor, verticalMinor, horizontalMajor, horizontalMinor };
    }
};

class OutlineTestPanel final : public Panel2D {
public:
    explicit OutlineTestPanel(const ViewportGeometry::Bounds& bounds) :
            SingletonAccessor(nullptr, "OutlineTestPanel")
        ,   Panel2D(nullptr, "OutlineTestPanel", false, false) {
        paddingLeft = bounds.paddingLeft;
        paddingRight = bounds.paddingRight;
        vertPadding = bounds.verticalPadding;
        PanelHostContext context;
        context.bounds = { 0.f, 0.f, float(bounds.width), float(bounds.height) };
        setHostContext(context);
    }
};

class OutlineRenderer final : public GLPanelRenderer {
public:
    OutlineRenderer() : GLPanelRenderer(nullptr) {}

    void setCurrentColour(const Color& colour) override {
        current = colour;
        colours.push_back(colour);
        commands += 'c';
    }
    void setCurrentColour(float red, float green, float blue) override {
        setCurrentColour(Color(red, green, blue));
    }
    void fillRect(float x1, float y1, float x2, float y2, bool scale) override {
        rectangles.push_back({ x1, y1, x2, y2, current, scale });
        commands += 'f';
    }
    void drawRect(float x1, float y1, float x2, float y2, bool scale) override {
        rectangles.push_back({ x1, y1, x2, y2, current, scale });
        commands += 'r';
    }
    void disableSmoothing() override { commands += 'd'; }
    void enableSmoothing() override { commands += 'e'; }

    Color current;
    std::vector<Color> colours;
    std::vector<ViewportOutlineRecipeOracle::Rect> rectangles;
    std::string commands;
};

void requireFill(const ViewportPresentation::Fill& fill, float x1, float y1, float x2, float y2, float brightness) {
    REQUIRE(fill.x1 == Approx(x1));
    REQUIRE(fill.y1 == Approx(y1));
    REQUIRE(fill.x2 == Approx(x2));
    REQUIRE(fill.y2 == Approx(y2));
    REQUIRE(fill.colour == Color(brightness));
}

void requireLine(const ViewportPresentation::Line& line, float x1, float y1, float x2, float y2, float brightness) {
    REQUIRE(line.x1 == Approx(x1));
    REQUIRE(line.y1 == Approx(y1));
    REQUIRE(line.x2 == Approx(x2));
    REQUIRE(line.y2 == Approx(y2));
    REQUIRE(line.colour == Color(brightness));
}

}

TEST_CASE("Panel outline delegates the frozen mask order, smoothing and original scaled rectangle arguments",
          "[viewport][presentation][outline][panel]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const std::array<ViewportGeometry::Bounds, 7> cases {
        ViewportGeometry::Bounds { 691, 157, 3, 3, 2 }, { 200, 120, 20, 30, 10 },
        { 100, 60 }, { 100, 60, 3, 0, 0 }, { 100, 60, 0, 4, 0 }, { 100, 60, 0, 0, 2 },
        { 100, 60, -3, 3, 0 }
    };
    for (const auto& bounds : cases) {
        const auto expected = ViewportOutlineRecipeOracle::original(bounds.width, bounds.height,
                bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding);
        const auto facts = ViewportPresentation::outline(bounds);
        REQUIRE(facts.maskColour == expected.maskColour);
        REQUIRE(facts.masks.size() == expected.masks.size());
        REQUIRE(facts.border.has_value() == expected.border.has_value());
        for (size_t i = 0; i < expected.masks.size(); ++i) {
            const auto& mask = expected.masks[i];
            requireFill(facts.masks[i], mask.x1, mask.y1, mask.x2, mask.y2, 0.1f);
        }
        OutlineRenderer renderer;
        OutlineTestPanel panel(bounds);
        panel.setPanelRenderer(&renderer);
        panel.drawOutline();
        REQUIRE(renderer.commands == "c" + std::string(expected.masks.size(), 'f') + (expected.border ? "dcre" : ""));
        REQUIRE(renderer.colours.front() == Color(0.1f));
        auto rectangles = expected.masks;
        if (expected.border) {
            rectangles.push_back(*expected.border);
            requireFill(*facts.border, expected.border->x1, expected.border->y1,
                        expected.border->x2, expected.border->y2, 0.2f);
            REQUIRE(renderer.colours.back() == Color(0.2f));
        }
        REQUIRE(renderer.rectangles.size() == rectangles.size());
        for (size_t i = 0; i < rectangles.size(); ++i) {
            const auto& actual = renderer.rectangles[i];
            const auto& rectangle = rectangles[i];
            REQUIRE(actual.x1 == rectangle.x1);
            REQUIRE(actual.y1 == rectangle.y1);
            REQUIRE(actual.x2 == rectangle.x2);
            REQUIRE(actual.y2 == rectangle.y2);
            REQUIRE(actual.colour == rectangle.colour);
            REQUIRE(actual.scale == rectangle.scale);
        }
    }
}

TEST_CASE("Projected outline preserves the original additional border transform without moving no-zoom masks",
          "[viewport][presentation][outline][projection]") {
    const ViewportGeometry::Bounds bounds { 691, 157, 3, 3, 2 };
    for (const auto zoom : { ZoomRect(), ZoomRect(0.2f, 0.15f, 0.4f, 0.7f) }) {
        const auto recipe = ViewportOutlineRecipeOracle::original(691, 157, 3, 3, 2);
        const auto border = ViewportOutlineRecipeOracle::projectedBorder(*recipe.border, 691, 157, 3, 3, 2, zoom);
        const auto frame = ViewportPresentation::projectOutline(bounds, zoom);
        REQUIRE(frame.fills.size() == 4);
        REQUIRE(frame.lines.size() == 4);
        REQUIRE(frame.overlays.empty());
        requireFill(frame.fills[0], 0, 0, 691, 2, 0.1f);
        requireFill(frame.fills[1], 0, 155, 691, 157, 0.1f);
        requireFill(frame.fills[2], 0, 155, 3, 2, 0.1f);
        requireFill(frame.fills[3], 688, 155, 691, 2, 0.1f);
        requireLine(frame.lines[0], border.x1, border.y1, border.x2, border.y1, 0.2f);
        requireLine(frame.lines[1], border.x2, border.y1, border.x2, border.y2, 0.2f);
        requireLine(frame.lines[2], border.x2, border.y2, border.x1, border.y2, 0.2f);
        requireLine(frame.lines[3], border.x1, border.y2, border.x1, border.y1, 0.2f);
        REQUIRE(border.x1 > bounds.width);
    }
    const auto unpadded = ViewportPresentation::projectOutline({ 691, 157 }, {});
    REQUIRE(unpadded.fills.empty());
    REQUIRE(unpadded.lines.empty());
}

TEST_CASE("Viewport layout keeps the full-height vertical bar and original corner ownership", "[viewport][presentation]") {
    struct Case {
        int width;
        int height;
        bool horizontal;
        bool vertical;
        int thickness;
        juce::Rectangle<int> plot;
        juce::Rectangle<int> horizontalBar;
        juce::Rectangle<int> verticalBar;
    };
    const std::array<Case, 6> cases {{
        { 101, 73, true, true, 8, { 0, 0, 93, 65 }, { 0, 65, 93, 8 }, { 93, 0, 8, 73 } },
        { 101, 73, true, false, 8, { 0, 0, 101, 65 }, { 0, 65, 101, 8 }, {} },
        { 101, 73, false, true, 8, { 0, 0, 93, 73 }, {}, { 93, 0, 8, 73 } },
        { 101, 73, false, false, 8, { 0, 0, 101, 73 }, {}, {} },
        { 101, 73, true, true, 5, { 0, 0, 96, 68 }, { 0, 68, 96, 5 }, { 96, 0, 5, 73 } },
        { 7, 6, true, true, 8, { 0, 0, -1, -2 }, { 0, -2, -1, 8 }, { -1, 0, 8, 6 } }
    }};

    for (const auto& entry : cases) {
        CAPTURE(entry.width, entry.height, entry.horizontal, entry.vertical, entry.thickness);
        const auto result = ViewportPresentation::layout(
                entry.width, entry.height, entry.horizontal, entry.vertical, entry.thickness);
        REQUIRE(result.plot == entry.plot);
        REQUIRE(result.horizontal == entry.horizontalBar);
        REQUIRE(result.vertical == entry.verticalBar);
    }

    REQUIRE(ViewportPresentation::layout(101, 73).plot == juce::Rectangle<int>(0, 0, 93, 65));
}

TEST_CASE("Viewport fills retain paint-size coordinates and the original extended-domain endpoints", "[viewport][presentation]") {
    ViewportGridFixture grid;
    ViewportPresentation::Spec spec;
    spec.bounds = { 200, 120, 20, 30, 10 };
    spec.zoom = ZoomRect(0.25f, 0.125f, 0.5f, 0.5f);
    spec.paintBounds = { 31, 47, 93, 61 };
    spec.xLimits = { -1.f, 2.f };
    spec.yLimits = { -2.f, 3.f };
    const auto result = background(spec, grid.views());

    REQUIRE(result.fills.size() == 5);
    requireFill(result.fills[0], 0, 0, 93, 61, 0.07f);
    requireFill(result.fills[1], -355, 0, -55, 61, 0.12f);
    requireFill(result.fills[2], 245, 0, 845, 61, 0.12f);
    requireFill(result.fills[3], 0, 585, 93, 185, 0.12f);
    requireFill(result.fills[4], 0, -15, 93, -415, 0.12f);
    REQUIRE(result.overlays.empty());

    spec.xLimits = { 4.f, 5.f };
    spec.yLimits = { -3.f, -2.f };
    REQUIRE(background(spec, grid.views()).fills.size() == 1);
    spec.fillBackground = false;
    REQUIRE(background(spec, grid.views()).fills.empty());
}

TEST_CASE("Viewport minor clipping uses viewport bounds while major and horizontal lines remain unclipped", "[viewport][presentation]") {
    ViewportGridFixture grid;
    grid.xMinor = { -0.5f, -0.375f, -0.25f, -0.125f, 0, 0.125f, 0.25f, 0.375f, 0.5f,
                    0.625f, 0.75f, 0.875f, 1, 1.125f, 1.25f, 1.375f, 1.5f };
    grid.xMajor = { -1.f, 1.5f };
    grid.yMinor = { -0.25f, 0.25f, 1.25f };
    grid.yMajor = { -1.f, 1.5f };
    grid.verticalMinor.resize(17);
    grid.verticalMajor.resize(2);
    grid.horizontalMinor.resize(3);
    grid.horizontalMajor.resize(2);
    const auto originalMinor = grid.xMinor;
    const auto originalMajor = grid.xMajor;
    const auto originalHorizontal = grid.yMinor;
    const auto originalHorizontalMajor = grid.yMajor;
    ViewportPresentation::Spec spec;
    spec.bounds = { 200, 120, 20, 30, 10 };
    spec.zoom = ZoomRect(0.25f, 0.125f, 0.5f, 0.5f);
    spec.grid = { 0.1f, 0.2f, 0.15f, 0.25f, false };
    spec.paintBounds = { 31, 47, 93, 61 };
    spec.minorBrightness = 0.17f;
    spec.majorBrightness = 0.29f;
    const auto result = background(spec, grid.views());

    REQUIRE(result.lines.size() == 12);
    const std::array<float, 5> minorX { 20, 57.5f, 95, 132.5f, 170 };
    for (std::size_t i = 0; i < minorX.size(); ++i) {
        requireLine(result.lines[i], minorX[i], 155, minorX[i], 35, 0.17f);
    }

    requireLine(result.lines[5], -25, 235, 185, 235, 0.17f);
    requireLine(result.lines[6], -25, 135, 185, 135, 0.17f);
    requireLine(result.lines[7], -25, -65, 185, -65, 0.17f);
    requireLine(result.lines[8], -355, 155, -355, 35, 0.29f);
    requireLine(result.lines[9], 395, 155, 395, 35, 0.29f);
    requireLine(result.lines[10], -25, 385, 185, 385, 0.29f);
    requireLine(result.lines[11], -25, -115, 185, -115, 0.29f);
    REQUIRE(grid.xMinor == originalMinor);
    REQUIRE(grid.xMajor == originalMajor);
    REQUIRE(grid.yMinor == originalHorizontal);
    REQUIRE(grid.yMajor == originalHorizontalMajor);
    REQUIRE(grid.verticalMinor.size() == 17);
    REQUIRE(grid.horizontalMinor.size() == 3);

    grid.xMinor.fill(9.f);
    grid.yMinor.fill(9.f);
    requireLine(result.lines[0], 20, 155, 20, 35, 0.17f);
    requireLine(result.lines[5], -25, 235, 185, 235, 0.17f);
}

TEST_CASE("Viewport horizontal grids retain original scalar transform rounding", "[viewport][presentation]") {
    ViewportGridFixture grid;
    grid.yMinor = { 0.193f, 0.617f, 1.041f };
    grid.yMajor = { -0.113f, 2.37f };
    grid.horizontalMinor.resize(3);
    grid.horizontalMajor.resize(2);
    ViewportPresentation::Spec spec;
    spec.bounds = { 197, 113, 17, 23, 7 };
    spec.zoom = ZoomRect(0.113f, 0.197f, 0.379f, 0.613f);
    spec.paintBounds = { 0, 0, 197, 113 };
    const auto result = background(spec, grid.views());
    const std::array<float, 5> values { 0.193f, 0.617f, 1.041f, -0.113f, 2.37f };
    REQUIRE(result.lines.size() == values.size());

    for (std::size_t i = 0; i < values.size(); ++i) {
        const float expected = ViewportGeometry::scaleY(values[i], spec.bounds, spec.zoom);
        REQUIRE(result.lines[i].y1 == expected);
        REQUIRE(result.lines[i].y2 == expected);
    }
}

TEST_CASE("Viewport presentation retains the original generated grid intervals and asymmetric endpoints", "[viewport][presentation]") {
    ViewportGridFixture grid;
    ViewportPresentation::Spec spec;
    spec.bounds = { 128, 128 };
    spec.paintBounds = { 0, 0, 128, 128 };
    ViewportGeometry::updateGrid(spec.bounds, spec.zoom, spec.grid, grid.views());
    const auto result = background(spec, grid.views());

    REQUIRE(grid.verticalMinor.size() == 65);
    REQUIRE(grid.verticalMinor.back() == 1.f);
    REQUIRE(result.lines.size() == 143);
    for (int i = 0; i < 64; ++i) {
        requireLine(result.lines[i], 2.f * i, 128, 2.f * i, 0, 0.085f);
        requireLine(result.lines[64 + i], 0, 126.f - 2.f * i, 128, 126.f - 2.f * i, 0.085f);
    }

    for (int i = 0; i < 8; ++i) {
        requireLine(result.lines[128 + i], 16.f * i, 128, 16.f * i, 0, 0.14f);
    }

    for (int i = 0; i < 7; ++i) {
        requireLine(result.lines[136 + i], 0, 112.f - 16.f * i, 128, 112.f - 16.f * i, 0.14f);
    }
}

TEST_CASE("Viewport clipping excludes exact right endpoints and singleton minor grids", "[viewport][presentation]") {
    ViewportGridFixture grid;
    grid.xMinor = { 0, 0.25f, 0.5f, 0.75f, 1 };
    grid.verticalMinor.resize(5);
    ViewportPresentation::Spec spec;
    spec.bounds = { 128, 128 };
    spec.paintBounds = { 0, 0, 128, 128 };
    spec.zoom = ZoomRect(0.25f, 0, 0.5f, 1);
    spec.fillBackground = false;
    const auto result = background(spec, grid.views());
    REQUIRE(result.fills.empty());
    REQUIRE(result.lines.size() == 2);
    requireLine(result.lines[0], 0, 128, 0, 0, 0.085f);
    requireLine(result.lines[1], 64, 128, 64, 0, 0.085f);

    grid.xMinor[0] = 0.5f;
    grid.verticalMinor.resize(1);
    REQUIRE(background(spec, grid.views()).lines.empty());
    grid.verticalMinor.resize(0);
    grid.xMajor[0] = 0.5f;
    grid.verticalMajor.resize(1);
    const auto majorOnly = background(spec, grid.views());
    REQUIRE(majorOnly.lines.size() == 1);
    requireLine(majorOnly.lines[0], 64, 128, 64, 0, 0.14f);

    spec.fillBackground = true;
    for (const auto bounds : { juce::Rectangle<int>(17, 23, 0, 128), { 17, 23, 128, 0 } }) {
        spec.paintBounds = bounds;
        const auto empty = background(spec, grid.views());
        REQUIRE(empty.fills.empty());
        REQUIRE(empty.lines.empty());
        REQUIRE(empty.overlays.empty());
    }
}
