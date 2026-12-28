#include <array>
#include <limits>
#include <type_traits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/HSliderPresentation.h>

namespace {

using HSliderPresentation::Input;
using HSliderPresentation::calculate;
using Catch::Approx;

Input horizontalInput() {
    Input input;
    input.width = 127;
    input.height = 17;
    return input;
}

Input verticalInput() {
    Input input;
    input.width = 17;
    input.height = 127;
    input.horizontal = false;
    return input;
}

}

TEST_CASE("HSlider uses original truncation, maximum-relative position and inset fill", "[hslider][presentation]") {
    struct Position {
        double value;
        int horizontal;
        int vertical;
        juce::Rectangle<int> horizontalFill;
        juce::Rectangle<int> verticalFill;
    };
    const std::array<Position, 8> positions {{
        { -0.01, -1, 128, { 2, 2, 0, 13 },   { 2, 124, 13, 1 } },
        { 0.0,    0, 127, { 2, 2, 0, 13 },   { 2, 124, 13, 1 } },
        { 0.001,  0, 126, { 2, 2, 0, 13 },   { 2, 124, 13, 1 } },
        { 0.125, 15, 111, { 2, 2, 15, 13 },  { 2, 109, 13, 16 } },
        { 0.25,  31,  95, { 2, 2, 31, 13 },  { 2, 93, 13, 32 } },
        { 0.5,   63,  63, { 2, 2, 63, 13 },  { 2, 61, 13, 64 } },
        { 1.0,  127,   0, { 2, 2, 123, 13 }, { 2, 2, 13, 123 } },
        { 1.25, 158, -31, { 2, 2, 123, 13 }, { 2, 2, 13, 123 } }
    }};

    for (const auto& position : positions) {
        CAPTURE(position.value);
        auto horizontal = horizontalInput();
        auto vertical = verticalInput();
        horizontal.value = position.value;
        vertical.value = position.value;
        REQUIRE(HSliderPresentation::sliderPosition(horizontal) == position.horizontal);
        REQUIRE(HSliderPresentation::sliderPosition(vertical) == position.vertical);
        REQUIRE(calculate(horizontal).second.fill.bounds == position.horizontalFill);
        REQUIRE(calculate(vertical).second.fill.bounds == position.verticalFill);

        horizontal.maximum = 2.0;
        horizontal.value = position.value * 2.0;
        REQUIRE(HSliderPresentation::sliderPosition(horizontal) == position.horizontal);
        REQUIRE(calculate(horizontal).second.fill.bounds == position.horizontalFill);
    }
}

TEST_CASE("HSlider preserves the original two paint passes and discrete alpha operations", "[hslider][presentation]") {
    auto input = horizontalInput();
    input.value = 0.5;
    input.colour = juce::Colour(37, 139, 221).withAlpha(0.1f);
    input.labelWidth = 15;
    const auto enabled = calculate(input);
    input.enabled = false;
    const auto disabled = calculate(input);

    static_assert(!std::is_copy_assignable_v<HSliderPresentation::Result>);
    static_assert(!std::is_copy_assignable_v<HSliderPresentation::Background>);
    static_assert(!std::is_copy_assignable_v<HSliderPresentation::SecondPass>);
    REQUIRE(enabled.first.visible);
    REQUIRE_FALSE(disabled.first.visible);
    REQUIRE(enabled.first.bounds == juce::Rectangle<int>(0, 0, 127, 17));
    REQUIRE(enabled.first.asset == HSliderPresentation::Asset::Blackground);
    REQUIRE(enabled.first.scanlines.horizontal);
    REQUIRE(enabled.first.scanlines.count == 9);
    REQUIRE(enabled.first.scanlines.spacing == 2);
    REQUIRE(enabled.first.scanlines.length == 127.f);
    REQUIRE(enabled.first.scanlines.ink == juce::Colours::black);
    REQUIRE(disabled.second.fill.bounds == enabled.second.fill.bounds);
    REQUIRE(disabled.second.text.baseline == enabled.second.text.baseline);
    REQUIRE(disabled.second.border.bounds == enabled.second.border.bounds);
    REQUIRE(enabled.second.fill.gradientStart == juce::Point<float>(0, 0));
    REQUIRE(enabled.second.fill.gradientEnd == juce::Point<float>(0, 17));
    REQUIRE(enabled.second.fill.opacity == 0.5f);
    const std::array<double, 4> stops { 0.0, 0.25, 0.75, 1.0 };
    const std::array<int, 4> alphas { 217, 122, 122, 217 };

    for (std::size_t i = 0; i < stops.size(); ++i) {
        const auto& stop = enabled.second.fill.stops[i];
        REQUIRE(stop.position == stops[i]);
        REQUIRE(stop.colour.getAlpha() == alphas[i]);
        REQUIRE(stop.colour.withAlpha(1.f) == input.colour.withAlpha(1.f));
    }

    REQUIRE(HSliderPresentation::defaultColour() == juce::Colour(255, 191, 66));
    REQUIRE(enabled.second.text.fontHeight == 7.4f);
    REQUIRE(enabled.second.text.baseline == juce::Point<int>(108, 11));
    REQUIRE(enabled.second.text.rotationRadians == 0.f);
    REQUIRE(enabled.second.text.ink == juce::Colour(153, 153, 153));
    REQUIRE(enabled.second.border.bounds == juce::Rectangle<int>(0, 0, 126, 16));
    REQUIRE(enabled.second.border.translation == juce::Point<float>(0.5f, 0.5f));
    REQUIRE(enabled.second.border.thickness == 1.f);

    const auto vertical = calculate(verticalInput());
    REQUIRE_FALSE(vertical.first.scanlines.horizontal);
    REQUIRE(vertical.first.scanlines.count == 9);
    REQUIRE(vertical.first.scanlines.length == 127.f);
    REQUIRE(vertical.second.fill.gradientEnd == juce::Point<float>(17, 0));
    REQUIRE(vertical.second.text.baseline == juce::Point<int>(6, 5));
    REQUIRE(vertical.second.text.rotationRadians == juce::MathConstants<float>::halfPi);
    REQUIRE(vertical.second.text.ink == juce::Colour(166, 166, 166));
}

TEST_CASE("HSlider feedback clamps geometry but retains the original over-range colour", "[hslider][presentation]") {
    struct Marker {
        float value;
        float horizontalX;
        float verticalY;
        juce::Colour ink;
    };
    const std::array<Marker, 5> markers {{
        { -0.2f,  0.5f,   126.5f, juce::Colours::grey },
        {  0.f,   0.5f,   126.5f, juce::Colours::grey },
        {  0.5f, 64.f,     63.5f, juce::Colours::grey },
        {  1.f, 127.5f,     0.5f, juce::Colours::grey },
        {  1.25f, 127.5f,   0.5f, juce::Colour(89, 22, 42) }
    }};

    for (const auto& marker : markers) {
        CAPTURE(marker.value);
        auto horizontal = horizontalInput();
        auto vertical = verticalInput();
        horizontal.feedbackVisible = true;
        horizontal.feedbackValue = marker.value;
        vertical.feedbackVisible = true;
        vertical.feedbackValue = marker.value;
        const auto h = calculate(horizontal).second.feedback;
        const auto v = calculate(vertical).second.feedback;
        REQUIRE(h.visible);
        REQUIRE(v.visible);
        REQUIRE(h.bounds.getX() == Approx(marker.horizontalX));
        REQUIRE(h.bounds.getY() == 2.f);
        REQUIRE(h.bounds.getWidth() == 2.f);
        REQUIRE(h.bounds.getHeight() == 13.f);
        REQUIRE(v.bounds.getX() == 2.f);
        REQUIRE(v.bounds.getY() == Approx(marker.verticalY));
        REQUIRE(v.bounds.getWidth() == 13.f);
        REQUIRE(v.bounds.getHeight() == 2.f);
        REQUIRE(h.ink == marker.ink);
        REQUIRE(v.ink == marker.ink);
    }

    REQUIRE_FALSE(calculate(horizontalInput()).second.feedback.visible);
}

TEST_CASE("HSlider exposes its defined position domain without normalizing finite values", "[hslider][presentation]") {
    auto input = horizontalInput();
    input.maximum = -2.0;
    input.value = -1.0;
    REQUIRE(HSliderPresentation::hasDefinedPosition(input));
    REQUIRE(HSliderPresentation::sliderPosition(input) == 63);
    input.value = std::numeric_limits<double>::max();
    REQUIRE_FALSE(HSliderPresentation::hasDefinedPosition(input));
    input.value = 0.5;

    for (double maximum : { 0.0, std::numeric_limits<double>::infinity(),
                            std::numeric_limits<double>::quiet_NaN() }) {
        input.maximum = maximum;
        REQUIRE_FALSE(HSliderPresentation::hasDefinedPosition(input));
    }

    input.maximum = 1.0;
    input.width = 1;
    input.value = double(std::numeric_limits<int>::max()) + 0.5;
    REQUIRE(HSliderPresentation::hasDefinedPosition(input));
    REQUIRE(HSliderPresentation::sliderPosition(input) == std::numeric_limits<int>::max());
    input.value += 0.5;
    REQUIRE_FALSE(HSliderPresentation::hasDefinedPosition(input));
    input.value = double(std::numeric_limits<int>::min()) - 0.5;
    REQUIRE(HSliderPresentation::hasDefinedPosition(input));
    REQUIRE(HSliderPresentation::sliderPosition(input) == std::numeric_limits<int>::min());
    input.value -= 0.5;
    REQUIRE_FALSE(HSliderPresentation::hasDefinedPosition(input));
}

TEST_CASE("HSlider tiny bounds retain empty insets without inventing a minimum control size", "[hslider][presentation]") {
    for (const auto size : { juce::Point<int>(0, 0), { 1, 1 }, { 3, 5 }, { 4, 4 } }) {
        for (bool horizontal : { true, false }) {
            Input input;
            input.width = size.x;
            input.height = size.y;
            input.horizontal = horizontal;
            input.value = 0.5;
            const auto presentation = calculate(input);
            REQUIRE(presentation.first.bounds.getWidth() == size.x);
            REQUIRE(presentation.first.bounds.getHeight() == size.y);
            REQUIRE(presentation.second.fill.bounds.isEmpty());
            REQUIRE(presentation.second.text.fontHeight == 7.4f);
        }
    }
}
