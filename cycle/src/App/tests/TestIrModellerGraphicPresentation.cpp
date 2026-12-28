#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Binary/Gradients.h>

#include "../../UI/Presentation/IrModellerGraphicPresentation.h"
#include "../../UI/Presentation/IrModellerPresentation.h"

namespace {

namespace Graphic = IrModellerGraphicPresentation;

Color originalPaletteColor(int index, float alpha) {
    static const auto image = juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    const auto pixel = image.getPixelAt(index, 0);
    return { pixel.getFloatRed(), pixel.getFloatGreen(), pixel.getFloatBlue(), alpha };
}

}

TEST_CASE("IR graphic preparation owns the original palette RGBA log stops and unpolarized impulse",
          "[cycle][ir-modeller][graphic-presentation][preparation]") {
    std::shared_ptr<const Graphic::Prepared> prepared;
    {
        std::array<float, 5> magnitudes { -0.2f, 0.1f, 0.2f, 0.5f, 1.3f };
        std::array<float, 4> impulse { -1.f, 0.f, 1.f, 0.5f };
        const auto originalMagnitudes = magnitudes;
        const auto originalImpulse = impulse;
        prepared = Graphic::prepare({ magnitudes.data(), int(magnitudes.size()) },
                { impulse.data(), int(impulse.size()) }, 50);
        REQUIRE(prepared != nullptr);
        REQUIRE(magnitudes == originalMagnitudes);
        REQUIRE(impulse == originalImpulse);
        const auto lessTension = Graphic::prepare({ magnitudes.data(), int(magnitudes.size()) }, {}, 5);
        REQUIRE(lessTension != nullptr);
        REQUIRE(lessTension->gradientY[2] == Catch::Approx(0.809476548355f).margin(0.000002f));
        magnitudes.fill(0.f);
        impulse.fill(0.f);
    }

    // Frozen indices/alpha and log coordinates from the old preDraw sequence at tension 50.
    const int paletteIndices[] { 0, 51, 102, 255, 511 };
    const float alpha[] { 0.f, 0.0992202758789f, 0.396881103516f, 0.4f, 0.4f };
    const float logY[] { 0.000000173819906373f, 0.760681091609f, 0.880067819759f, 0.950178850673f, 1.f };
    REQUIRE(prepared->gradientY.size() == 5);
    REQUIRE(prepared->gradientColors.size() == 5);
    REQUIRE(prepared->gradientY.front() > 0.f);
    for (int index = 0; index < 5; ++index) {
        CAPTURE(index);
        const auto expected = originalPaletteColor(paletteIndices[index], alpha[index]);
        const auto& color = prepared->gradientColors[index];
        REQUIRE(color.v[0] == expected.v[0]);
        REQUIRE(color.v[1] == expected.v[1]);
        REQUIRE(color.v[2] == expected.v[2]);
        REQUIRE(color.alpha() == Catch::Approx(expected.alpha()).margin(0.0000001f));
        REQUIRE(prepared->gradientY[index] == Catch::Approx(logY[index]).margin(0.000002f));
    }
    const std::vector<float> expectedX { 0.0625f, 0.296875f, 0.53125f, 0.765625f };
    const std::vector<float> expectedY { 0.f, 0.5f, 1.f, 0.75f };
    REQUIRE(prepared->impulseX == expectedX);
    REQUIRE(prepared->impulseY == expectedY);
}

TEST_CASE("IR magnitude reduction preserves phase averages floor ratio and clipping after reduction",
          "[cycle][ir-modeller][graphic-presentation][reduction]") {
    const std::array<Color, 2> pairColors { originalPaletteColor(127, 0.4f), originalPaletteColor(383, 0.4f) };
    for (int size : { 1024, 1536, 767 }) {
        CAPTURE(size);
        std::vector<float> magnitudes(size);
        if (size == 1024) {
            const float pairPattern[] { -0.5f, 1.f, 0.25f, 1.25f };
            for (int index = 0; index < size; ++index) {
                magnitudes[index] = pairPattern[index % 4];
            }
        } else if (size == 1536) {
            const float triplePattern[] { -1.f, 0.5f, 1.25f };
            for (int index = 0; index < size; ++index) {
                magnitudes[index] = triplePattern[index % 3];
            }
        } else {
            Buffer<float>(magnitudes.data(), 512).set(0.25f);
            Buffer<float>(magnitudes.data() + 512, size - 512).set(1.f);
        }
        const auto original = magnitudes;
        const auto prepared = Graphic::prepare({ magnitudes.data(), size }, {}, 50);
        REQUIRE(prepared != nullptr);
        REQUIRE(magnitudes == original);
        REQUIRE(prepared->gradientY.size() == 512);
        REQUIRE(prepared->gradientColors.size() == 512);
        for (int index = 0; index < 512; ++index) {
            CAPTURE(index);
            const auto& expected = pairColors[size == 1024 ? index % 2 : 0];
            REQUIRE(prepared->gradientColors[index] == expected);
        }
    }
}

TEST_CASE("IR projection keeps gradient Y unzoomed fractional gradient X and the zoomed pink trace",
          "[cycle][ir-modeller][graphic-presentation][projection]") {
    std::array<float, 5> magnitudes { 0.f, 0.25f, 0.5f, 0.75f, 1.f };
    std::array<float, 4> impulse { -1.f, 0.f, 1.f, 0.5f };
    const auto prepared = Graphic::prepare({ magnitudes.data(), int(magnitudes.size()) },
            { impulse.data(), int(impulse.size()) }, 50);
    REQUIRE(prepared != nullptr);
    const auto normalizedY = prepared->gradientY;
    const ViewportGeometry::Bounds bounds { 647, 200 };
    const auto full = Graphic::project(*prepared, bounds, {});
    auto zoomed = Graphic::project(*prepared, bounds, { 0.125f, 0.25f, 0.5f, 0.5f });
    REQUIRE(full.firstX == 40.4375f);
    REQUIRE(full.lastX == 647.f);
    REQUIRE(zoomed.firstX == -80.875f);
    REQUIRE(zoomed.lastX == 1132.25f);
    REQUIRE(zoomed.gradientY == full.gradientY);
    REQUIRE(zoomed.gradientColors == prepared->gradientColors);
    REQUIRE(zoomed.gradientY[2] == Catch::Approx(23.9864360482f).margin(0.0004f));
    const std::vector<float> expectedX { -80.875f, 222.40625f, 525.6875f, 828.96875f };
    const std::vector<float> expectedY { 300.f, 100.f, -100.f, 0.f };
    REQUIRE(zoomed.impulseX == expectedX);
    REQUIRE(zoomed.impulseY == expectedY);
    REQUIRE(zoomed.strokeColor == Color(1.f, 0.62f, 0.7f, 0.75f));
    REQUIRE(zoomed.strokeWidth == 1.5f);
    REQUIRE(zoomed.underlayMasks.size() == 1);
    REQUIRE(zoomed.underlayLines.size() == 1);
    const auto& mask = zoomed.underlayMasks.front();
    REQUIRE(mask.x1 == 0.f);
    REQUIRE(mask.y1 == 200.f);
    REQUIRE(mask.x2 == -80.f);
    REQUIRE(mask.y2 == 0.f);
    REQUIRE(mask.colour == Color(0.1f, 0.1f, 0.1f, 0.5f));
    REQUIRE(zoomed.underlayLines.front().colour == Color(0.2f, 0.2f, 0.2f));

    const auto other = Graphic::project(*prepared, bounds, { 0.125f, 0.25f, 0.5f, 0.5f });
    zoomed.gradientY[0] = -999.f;
    zoomed.gradientColors[0] = Color(1.f);
    zoomed.impulseX[0] = -999.f;
    zoomed.impulseY[0] = -999.f;
    REQUIRE(other.gradientY == full.gradientY);
    REQUIRE(other.gradientColors == prepared->gradientColors);
    REQUIRE(other.impulseX[0] == -80.875f);
    REQUIRE(other.impulseY[0] == 300.f);
    REQUIRE(prepared->gradientY == normalizedY);
    REQUIRE(prepared->impulseX.front() == 0.0625f);
    REQUIRE(prepared->impulseY.front() == 0.f);
}

TEST_CASE("IR padding underlay is gated by graphic magnitudes while the static post border remains separate",
          "[cycle][ir-modeller][graphic-presentation][layers]") {
    std::array<float, 2> impulse { -1.f, 1.f };
    REQUIRE(Graphic::prepare({}, { impulse.data(), int(impulse.size()) }, 50) == nullptr);
    const auto empty = Graphic::project({}, { 640, 100 }, {});
    REQUIRE(empty.underlayMasks.empty());
    REQUIRE(empty.underlayLines.empty());
    REQUIRE(empty.gradientY.empty());
    REQUIRE(empty.impulseX.empty());

    std::array<float, 2> magnitudes { 0.25f, 0.75f };
    const auto prepared = Graphic::prepare({ magnitudes.data(), int(magnitudes.size()) }, {}, 50);
    REQUIRE(prepared != nullptr);
    const auto frame = Graphic::project(*prepared, { 640, 100 }, {});
    REQUIRE(frame.underlayMasks.size() == 1);
    REQUIRE(frame.underlayLines.size() == 1);
    REQUIRE(frame.gradientY.size() == 2);
    REQUIRE(frame.impulseX.empty());
    REQUIRE(frame.impulseY.empty());

    const auto presentation = IrModellerPresentation::curve();
    REQUIRE(presentation.layers != nullptr);
    const auto layers = presentation.layers({ 640, 100 }, {}, presentation.grid);
    REQUIRE(layers.underlayFills.empty());
    REQUIRE(layers.underlayLines.empty());
    REQUIRE(layers.foreground.lines.size() == 4);
}
