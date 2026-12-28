#include <array>
#include <cmath>
#include <limits>
#include <type_traits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/KnobPresentation.h>

namespace {

KnobPresentation::Input resizedInput(int width = 28, int height = 28, double value = 0.5) {
    KnobPresentation::Input input;
    input.width = width;
    input.height = height;
    input.value = value;
    input.radii = KnobPresentation::resizedFactors(width, height);
    return input;
}

using Catch::Approx;

}

TEST_CASE("Knob retains original resize factors, centred radii and the 28-pixel glow cutoff", "[knob][presentation]") {
    struct Size {
        int width;
        int height;
        float inner;
        float outer;
        float glow;
    };
    const std::array<Size, 6> sizes {{
        { 24, 24, 6.84f, 9.48f, 2.f },
        { 28, 28, 7.98f, 11.06f, 3.f },
        { 35, 35, 9.975f, 13.825f, 3.f },
        { 35, 24, 6.84f, 9.48f, 2.f },
        { 24, 35, 6.84f, 9.48f, 2.f },
        { 16, 16, 4.56f, 6.56f, 2.f }
    }};
    for (const auto& size : sizes) {
        CAPTURE(size.width, size.height);
        const auto input = resizedInput(size.width, size.height);
        const auto spec = KnobPresentation::calculate(input);
        REQUIRE(input.radii.inner == 0.57f);
        REQUIRE(spec.geometry.centre == juce::Point<float>(size.width / 2.f, size.height / 2.f));
        REQUIRE(spec.geometry.innerRadius == Approx(size.inner));
        REQUIRE(spec.geometry.outerRadius == Approx(size.outer));
        REQUIRE(spec.glow.radius == size.glow);
        REQUIRE(spec.glow.colour == juce::Colours::black.withAlpha(0.3f));
    }
    const KnobPresentation::Input initial;
    REQUIRE(initial.radii.inner == 0.6f);
    REQUIRE(initial.radii.band == 0.3f);
    REQUIRE(initial.gapAngle == 1.2f);
    REQUIRE(KnobPresentation::defaultColour() == juce::Colour(166, 166, 166));
    REQUIRE(std::isinf(KnobPresentation::resizedFactors(0, 0).band));
}

TEST_CASE("Knob light arc shrinks with value while the band and right-gap divider stay fixed", "[knob][presentation]") {
    const auto zero = KnobPresentation::calculate(resizedInput(28, 28, 0));
    const auto middle = KnobPresentation::calculate(resizedInput());
    const auto one = KnobPresentation::calculate(resizedInput(28, 28, 1));
    static_assert(!std::is_copy_assignable_v<KnobPresentation::Result>);
    const juce::Point<float> left(4.48f, 14);
    const juce::Point<float> right(23.52f, 14);
    const juce::Point<float> top(14, 4.48f);
    const juce::Point<float> gap(14, 23.52f);
    for (const auto* spec : { &zero, &middle, &one }) {
        REQUIRE(spec->band.contains(left));
        REQUIRE(spec->band.contains(right));
        REQUIRE(spec->band.contains(top));
        REQUIRE_FALSE(spec->band.contains(gap));
        REQUIRE_FALSE(spec->band.contains(spec->geometry.centre));
        REQUIRE(spec->divider.line == zero.divider.line);
        REQUIRE(spec->divider.ink == juce::Colours::black);
        REQUIRE(spec->divider.thickness == 1.f);
    }
    REQUIRE(zero.band == middle.band);
    REQUIRE(zero.band == one.band);
    REQUIRE(zero.light.contains(left));
    REQUIRE(zero.light.contains(right));
    REQUIRE_FALSE(middle.light.contains(left));
    REQUIRE(middle.light.contains(right));
    REQUIRE_FALSE(one.light.contains(left));
    REQUIRE_FALSE(one.light.contains(right));
    REQUIRE(zero.geometry.valueAngle == zero.geometry.startAngle);
    REQUIRE(one.geometry.valueAngle == Approx(one.geometry.endAngle));
    REQUIRE(middle.geometry.valueAngle == Approx(2 * juce::MathConstants<float>::pi));
    REQUIRE(zero.geometry.dividerAngle == 0.6f);
    REQUIRE(zero.divider.line.getStartX() == Approx(18.505847f));
    REQUIRE(zero.divider.line.getStartY() == Approx(20.586178f));
    REQUIRE(zero.divider.line.getEndX() == Approx(20.244946f));
    REQUIRE(zero.divider.line.getEndY() == Approx(23.128212f));
}

TEST_CASE("Knob retains original radial gradient endpoints, source alpha and centred text truncation", "[knob][presentation]") {
    auto input = resizedInput();
    input.colour = juce::Colour(37, 139, 221).withAlpha(0.35f);
    const auto spec = KnobPresentation::calculate(input);
    REQUIRE(spec.darkGradient.inner == juce::Colour::greyLevel(0.17f));
    REQUIRE(spec.darkGradient.centre == juce::Point<float>(14, 19));
    REQUIRE(spec.darkGradient.outer == input.colour);
    REQUIRE(spec.darkGradient.edge == juce::Point<float>(-5, -5));
    REQUIRE(spec.lightGradient.inner == juce::Colour(204, 204, 204));
    REQUIRE(spec.lightGradient.centre == juce::Point<float>(14, 14));
    REQUIRE(spec.lightGradient.outer == juce::Colour::greyLevel(0.3f));
    REQUIRE(spec.lightGradient.edge == juce::Point<float>(0, 0));
    REQUIRE(KnobPresentation::textForBounds(28, 28, 15).baseline == juce::Point<int>(6, 17));
    REQUIRE(KnobPresentation::textForBounds(35, 35, 15).baseline == juce::Point<int>(10, 20));
    REQUIRE(KnobPresentation::textForBounds(24, 24, 31).baseline == juce::Point<int>(-3, 15));
    REQUIRE(KnobPresentation::textForBounds(28, 28, 15).ink == juce::Colour(153, 153, 153));
    REQUIRE(KnobPresentation::textForBounds(28, 28, 15).fontHeight == 7.4f);
}

TEST_CASE("Knob defines finite geometry without adding value normalization or changing resize lifecycle", "[knob][presentation]") {
    auto input = resizedInput();
    REQUIRE(KnobPresentation::hasDefinedGeometry(input));
    input.value = 1.25;
    REQUIRE(KnobPresentation::hasDefinedGeometry(input));
    REQUIRE(KnobPresentation::calculate(input).geometry.valueAngle > KnobPresentation::calculate(resizedInput(28, 28, 1)).geometry.endAngle);
    for (double value : { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::max() }) {
        input.value = value;
        REQUIRE_FALSE(KnobPresentation::hasDefinedGeometry(input));
    }
    input = resizedInput();
    input.width = 0;
    REQUIRE_FALSE(KnobPresentation::hasDefinedGeometry(input));
    input.width = 28;
    input.height = -1;
    REQUIRE_FALSE(KnobPresentation::hasDefinedGeometry(input));
}
