#include <memory>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Inter/Interactor.h"
#include "UI/Panels/GLPanelRenderer.h"
#include "UI/Panels/Panel2D.h"
#include "UI/Presentation/CurvePresentation.h"

namespace {

void requirePosition(const ColorPos& position, float x, float y, const Color& colour) {
    REQUIRE(position.x == Catch::Approx(x));
    REQUIRE(position.y == y);
    REQUIRE(position.c == colour);
}

class RecordingCurveRenderer final : public GLPanelRenderer {
public:
    RecordingCurveRenderer() : GLPanelRenderer(nullptr) {}

    void fillAndOutlineColoured(
            const std::vector<ColorPos>& positions,
            float baseY,
            float baseAlpha,
            bool fill,
            bool outline) override {
        product.positions = positions;
        product.baseY = baseY;
        product.baseAlpha = baseAlpha;
        filled = fill;
        outlined = outline;
    }

    void setCurrentLineWidth(float width) override {
        lineWidths.push_back(width);
    }

    CurvePresentation::Product product;
    std::vector<float> lineWidths;
    bool filled {};
    bool outlined {};
};

class CurveTestPanel final : public Panel2D {
public:
    explicit CurveTestPanel(Interactor& input) :
            SingletonAccessor(nullptr, "CurveTestPanel")
        ,   Panel2D(nullptr, "CurveTestPanel", true, false) {
        paddingLeft = 0;
        paddingRight = 0;
        vertPadding = 0;

        PanelHostContext context;
        context.bounds = { 0.f, 0.f, 100.f, 100.f };
        setHostContext(context);
        zoomPanel = std::make_unique<ZoomPanel>(nullptr, ZoomContext(this, nullptr, false, false));
        setInteractor(&input);
    }

    ~CurveTestPanel() override {
        setInteractor(nullptr);
    }
};

}

TEST_CASE("Source curve sections preserve rasterizer indices and the exclusive guard end", "[curve][presentation]") {
    alignas(64) float x[] { -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    const Buffer<float> waveX(x, 16);
    struct Selection {
        juce::Range<float> limits;
        int zeroIndex;
        int oneIndex;
        int start;
        int size;
    };
    const Selection selections[] {
        { { 0.f, 1.f },       6,   9, 2, 11 },
        { { 0.f, 1.f },       4,   4, 4,  4 },
        { { 0.f, 1.f },       5,   5, 1,  8 },
        { { 0.f, 1.f },       0,  14, 0, 15 },
        { { 0.f, 1.f },      -3,   0, 0,  4 },
        { { 0.f, 1.f },      20,   0, 4,  0 },
        { { 2.5f, 7.5f },   99,  99, 3,  9 },
        { { -20.f, 20.f },  99,  99, 0, 15 },
        { { -3.5f, -1.5f }, 99,  99, 1,  2 }
    };

    for (const auto& selection : selections) {
        CAPTURE(selection.limits.getStart(), selection.limits.getEnd(), selection.zeroIndex, selection.oneIndex);
        const auto section = CurvePresentation::sourceSection(
                waveX, selection.limits, selection.zeroIndex, selection.oneIndex);
        REQUIRE(section.start == selection.start);
        REQUIRE(section.size == selection.size);
    }
}

TEST_CASE("Curve alpha uses the exact legacy vector operations before screen scaling", "[curve][presentation]") {
    alignas(64) float y[] { -4.f, -2.f, -1.f, -0.5f, 0.f, 0.5f, 1.f, 2.f, 4.f };
    alignas(64) float alpha[10] {};
    alignas(64) float delegated[10] {};
    const float expected[] { -0.25f, 0.f, 0.125f, 0.1875f, 0.25f, 0.1875f, 0.125f, 0.f, -0.25f };
    alpha[9] = 123.f;
    delegated[9] = 123.f;

    CurvePresentation::prepareAlpha(Buffer<float>(y, 9), Buffer<float>(alpha, 9), 0.5f);
    Panel2D::prepareAlpha(Buffer<float>(y, 9), Buffer<float>(delegated, 9), 0.5f);

    for (int i = 0; i < 9; ++i) {
        CAPTURE(i);
        REQUIRE(alpha[i] == expected[i]);
        REQUIRE(delegated[i] == expected[i]);
    }

    REQUIRE(alpha[9] == 123.f);
    REQUIRE(delegated[9] == 123.f);
    REQUIRE(y[0] == -4.f);
    REQUIRE(y[8] == 4.f);
}

TEST_CASE("Curve clipping retains the legacy lead-in alpha and first point past the right edge", "[curve][presentation]") {
    alignas(64) float x[] { -30, -20, -10, 0, 100, 110, 120 };
    alignas(64) float y[] { 20, 20, 20, 20, 20, 20, 20 };
    alignas(64) float alpha[] { 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f };
    const BufferXY scaled { Buffer<float>(x, 7), Buffer<float>(y, 7) };
    const Color above(0.8f, 0.2f, 0.1f, 0.5f);
    const Color below(0.1f, 0.3f, 0.9f, 0.75f);
    const auto product = CurvePresentation::colouredCurve(
            scaled, Buffer<float>(alpha, 7), 100, 50.f, true, above, below);

    REQUIRE(product.positions.size() == 5);
    requirePosition(product.positions[0], -15.f, 20.f, above.withAlpha(0.125f));
    requirePosition(product.positions[1], -10.f, 20.f, above.withAlpha(0.375f));
    requirePosition(product.positions[2], 0.f, 20.f, above.withAlpha(0.5f));
    requirePosition(product.positions[3], 100.f, 20.f, above.withAlpha(0.625f));
    requirePosition(product.positions[4], 110.f, 20.f, above.withAlpha(0.75f));
}

TEST_CASE("Bipolar curves split strict crossings into adjacent section colours", "[curve][presentation]") {
    alignas(64) float x[] { 0, 10, 20, 30 };
    alignas(64) float y[] { 25, 75, 25, 50 };
    alignas(64) float alpha[] { 0.125f, 0.25f, 0.375f, 0.5f };
    const BufferXY scaled { Buffer<float>(x, 4), Buffer<float>(y, 4) };
    const Color above(0.8f, 0.2f, 0.1f, 0.5f);
    const Color below(0.1f, 0.3f, 0.9f, 0.75f);
    const auto product = CurvePresentation::colouredCurve(
            scaled, Buffer<float>(alpha, 4), 100, 50.f, true, above, below);

    REQUIRE(product.baseY == 50.f);
    REQUIRE(product.baseAlpha == 0.1f);
    REQUIRE(product.positions.size() == 9);
    requirePosition(product.positions[0], -5.f, 25.f, above.withAlpha(0.125f));
    requirePosition(product.positions[1], 0.f, 25.f, above.withAlpha(0.125f));
    requirePosition(product.positions[2], 5.f, 50.f, above.withAlpha(0.125f));
    requirePosition(product.positions[3], 5.001f, 50.f, below.withAlpha(0.125f));
    requirePosition(product.positions[4], 10.f, 75.f, below.withAlpha(0.25f));
    requirePosition(product.positions[5], 15.f, 50.f, below.withAlpha(0.25f));
    requirePosition(product.positions[6], 15.001f, 50.f, above.withAlpha(0.25f));
    requirePosition(product.positions[7], 20.f, 25.f, above.withAlpha(0.375f));
    requirePosition(product.positions[8], 30.f, 50.f, above.withAlpha(0.5f));
}

TEST_CASE("Unipolar curves retain the initial section colour without crossing splits", "[curve][presentation]") {
    alignas(64) float x[] { 0, 10 };
    alignas(64) float y[] { 75, 25 };
    alignas(64) float alpha[] { 0.125f, 0.25f };
    const BufferXY scaled { Buffer<float>(x, 2), Buffer<float>(y, 2) };
    const Color above(0.8f, 0.2f, 0.1f, 0.5f);
    const Color below(0.1f, 0.3f, 0.9f, 0.75f);
    const auto product = CurvePresentation::colouredCurve(
            scaled, Buffer<float>(alpha, 2), 100, 50.f, false, above, below);

    REQUIRE(product.positions.size() == 3);
    requirePosition(product.positions[0], -5.f, 75.f, below.withAlpha(0.125f));
    requirePosition(product.positions[1], 0.f, 75.f, below.withAlpha(0.125f));
    requirePosition(product.positions[2], 10.f, 25.f, below.withAlpha(0.25f));
}

TEST_CASE("Empty and single-sample curves are safe and presentation positions own their values", "[curve][presentation]") {
    const Color above(0.8f, 0.2f, 0.1f, 0.5f);
    const Color below(0.1f, 0.3f, 0.9f, 0.75f);
    const auto emptySection = CurvePresentation::sourceSection({}, { 0.f, 1.f }, 0, 0);
    REQUIRE(emptySection.start == 0);
    REQUIRE(emptySection.size == 0);
    CurvePresentation::prepareAlpha({}, {}, 0.5f);
    const auto empty = CurvePresentation::colouredCurve({}, {}, 100, 50.f, true, above, below);
    REQUIRE(empty.positions.empty());
    REQUIRE(empty.baseY == 50.f);
    REQUIRE(empty.baseAlpha == 0.1f);

    alignas(64) float x[] { 10.f };
    alignas(64) float y[] { 0.5f };
    alignas(64) float alpha[] { 123.f };
    const auto singleSection = CurvePresentation::sourceSection(Buffer<float>(x, 1), { 0.f, 1.f }, 0, 0);
    REQUIRE(singleSection.start == 0);
    REQUIRE(singleSection.size == 0);
    CurvePresentation::prepareAlpha(Buffer<float>(y, 1), Buffer<float>(alpha, 1), 0.5f);
    REQUIRE(alpha[0] == 0.1875f);

    y[0] = 50.f;
    const BufferXY scaled { Buffer<float>(x, 1), Buffer<float>(y, 1) };
    const auto single = CurvePresentation::colouredCurve(
            scaled, Buffer<float>(alpha, 1), 100, 50.f, true, above, below);
    x[0] = 999.f;
    y[0] = 999.f;
    alpha[0] = 999.f;

    REQUIRE(single.positions.size() == 2);
    requirePosition(single.positions[0], 5.f, 50.f, below.withAlpha(0.1875f));
    requirePosition(single.positions[1], 10.f, 50.f, below.withAlpha(0.1875f));
}

TEST_CASE("Panel2D submits curve fill alpha and requests both original renderer passes", "[curve][presentation][panel]") {
    juce::ScopedJuceInitialiser_GUI gui;
    Interactor input(nullptr, "CurveTestInput", Dimensions(Vertex::Phase, Vertex::Amp));
    RecordingCurveRenderer renderer;
    CurveTestPanel panel(input);
    panel.setPanelRenderer(&renderer);
    input.state.mouseFlags[PanelState::WithinReshapeThresh] = true;

    alignas(64) float x[] { 0, 10 };
    alignas(64) float y[] { 25, 75 };
    alignas(64) float alpha[] { 0.125f, 0.25f };
    BufferXY scaled { Buffer<float>(x, 2), Buffer<float>(y, 2) };
    const Color above(0.8f, 0.2f, 0.1f, 0.5f);
    const Color below(0.1f, 0.3f, 0.9f, 0.75f);
    panel.drawCurvesFrom(scaled, Buffer<float>(alpha, 2), above, below);

    const std::vector<float> expectedWidths { 2.f, 1.f };
    REQUIRE(renderer.lineWidths == expectedWidths);
    REQUIRE(renderer.filled);
    REQUIRE(renderer.outlined);
    REQUIRE(renderer.product.baseY == 50.f);
    REQUIRE(renderer.product.baseAlpha == 0.1f);
    REQUIRE(renderer.product.positions.size() == 5);
    requirePosition(renderer.product.positions[0], -5.f, 25.f, above.withAlpha(0.125f));
    requirePosition(renderer.product.positions[2], 5.f, 50.f, above.withAlpha(0.125f));
    requirePosition(renderer.product.positions[3], 5.001f, 50.f, below.withAlpha(0.125f));
    requirePosition(renderer.product.positions[4], 10.f, 75.f, below.withAlpha(0.25f));
}
