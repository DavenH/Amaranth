#include <array>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/TwoStateButtonPresentation.h>

namespace {

using TwoStateButtonPresentation::ImageRole;
using TwoStateButtonPresentation::Input;
using TwoStateButtonPresentation::calculate;

}

TEST_CASE("TwoStateButton selects the externally owned state without normalizing non-First values", "[two-state-button][presentation]") {
    static_assert(!std::is_copy_assignable_v<TwoStateButtonPresentation::Result>);
    Input input { 31, 27, { 24, 24 }, { 30, 20 } };
    const auto first = calculate(input);
    REQUIRE(first.image == ImageRole::First);
    REQUIRE(first.destination == juce::Rectangle<int>(3, 1, 24, 24));
    for (int state : { 1, -1, 7 }) {
        input.state = state;
        const auto second = calculate(input);
        REQUIRE(second.image == ImageRole::Second);
        REQUIRE(second.destination == juce::Rectangle<int>(0, 3, 30, 20));
        REQUIRE(second.source == first.source);
    }
}

TEST_CASE("TwoStateButton centres in component bounds with the original negative odd bit shift", "[two-state-button][presentation]") {
    struct Geometry {
        int width;
        int height;
        juce::Rectangle<int> destination;
    };
    const std::array<Geometry, 5> cases {{
        { 24, 24, { 0, 0, 24, 24 } },
        { 25, 23, { 0, -1, 24, 24 } },
        { 31, 27, { 3, 1, 24, 24 } },
        { 16, 16, { -4, -4, 24, 24 } },
        { 1, 1, { -12, -12, 24, 24 } }
    }};
    for (const auto& entry : cases) {
        const auto result = calculate({ entry.width, entry.height });
        REQUIRE(result.destination == entry.destination);
        REQUIRE(result.source == juce::Rectangle<int>(0, 0, 24, 24));
    }
    REQUIRE(calculate({ 24, 24, { 25, 27 } }).destination == juce::Rectangle<int>(-1, -2, 25, 27));
}

TEST_CASE("TwoStateButton preserves first-image source extents for unequal and cropped images", "[two-state-button][presentation]") {
    Input input { 24, 24, { 12, 18 }, { 30, 20 }, 1 };
    const auto second = calculate(input);
    REQUIRE(second.destination == juce::Rectangle<int>(-3, 2, 30, 20));
    REQUIRE(second.source == juce::Rectangle<int>(0, 0, 12, 18));
    input.state = 0;
    REQUIRE(calculate(input).destination == juce::Rectangle<int>(6, 3, 12, 18));
    REQUIRE(calculate(input).source == second.source);
    input.firstImageSize = { 30, 20 };
    input.secondImageSize = { 12, 18 };
    input.state = 1;
    REQUIRE(calculate(input).destination == juce::Rectangle<int>(6, 3, 12, 18));
    REQUIRE(calculate(input).source == juce::Rectangle<int>(0, 0, 30, 20));
}
