#include <array>

#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/ConsoleState.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "../../Inter/TimePointerInteraction.h"
#include "../../UI/Presentation/GuideCurvePresentation.h"

TEST_CASE("Time coordinates borrow the penultimate processed column and preserve sample endpoint feedback",
          "[authoring-feedback][time][presentation]") {
    REQUIRE(TimePointerInteraction::coordinateColumnIndex(1.f, 0) == -1);
    REQUIRE(TimePointerInteraction::coordinateColumnIndex(1.f, 1) == -1);
    REQUIRE(TimePointerInteraction::coordinateColumnIndex(1.f, 2) == 0);
    REQUIRE(TimePointerInteraction::coordinateColumnIndex(1.f, 4) == 2);
    REQUIRE(TimePointerInteraction::coordinateColumnIndex(0.5f, 4) == 1);
    const std::array<float, 4> column { -0.5f, -0.25f, 0.25f, 0.5f };
    const Buffer<const float> view(column.data(), int(column.size()));
    REQUIRE(TimePointerInteraction::coordinates(view, 0.125f)
            == juce::String::fromUTF8("0.25 \xcf\x80, -0.75"));
    REQUIRE(TimePointerInteraction::coordinates(view, 1.5f)
            == juce::String::fromUTF8("3.00 \xcf\x80, 1.00"));
    REQUIRE(TimePointerInteraction::coordinates(view, -0.25f)
            == juce::String::fromUTF8("-0.50 \xcf\x80, -1.00"));
    REQUIRE(TimePointerInteraction::coordinates({}, 0.25f)
            == juce::String::fromUTF8("0.50 \xcf\x80, 0.00"));
}

TEST_CASE("Guide padded coordinates and selected-box feedback retain original console priority behavior",
          "[authoring-feedback][guide][selection][presentation]") {
    REQUIRE(GuideCurvePresentation::pointerCoordinates(0.05f, 1.25f, 0.05) == "0.00, 1.25");
    REQUIRE(GuideCurvePresentation::pointerCoordinates(0.5f, -0.25f, 0.05) == "0.50, -0.25");
    REQUIRE(GuideCurvePresentation::pointerCoordinates(0.95f, 0.5f, 0.05) == "1.00, 0.50");
    const auto feedback = SelectionOverlayPresentation::interiorFeedback();
    ConsoleState console;
    console.setMouseUsage(feedback.usage);
    console.setKeys(feedback.keys);
    REQUIRE(console.write(feedback.text, feedback.priority).accepted);
    REQUIRE(console.snapshot().text == "Dismiss with right click (without shift)");
    REQUIRE(console.snapshot().priority == IConsole::CriticalPriority);
    REQUIRE(console.snapshot().keys == "a");
    REQUIRE(console.snapshot().usage.left);
    REQUIRE(console.snapshot().usage.middle);
    REQUIRE_FALSE(console.snapshot().usage.right);
    REQUIRE_FALSE(console.snapshot().usage.scroll);
    const auto coordinates = GuideCurvePresentation::pointerCoordinates(0.5f, 0.5f, 0.05);
    REQUIRE(console.write(coordinates).accepted);
    REQUIRE_FALSE(console.write(feedback.text, feedback.priority).accepted);
    REQUIRE(console.snapshot().text == "0.50, 0.50");
}
