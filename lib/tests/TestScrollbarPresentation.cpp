#include <array>

#include <catch2/catch_test_macros.hpp>

#include "UI/Presentation/ScrollbarPresentation.h"

TEST_CASE("Scrollbar frames retain half pixels, absolute thumb starts and the original width threshold", "[scrollbar][presentation]") {
    struct Case {
        juce::Rectangle<int> bounds;
        bool vertical;
        int start;
        int size;
        juce::Rectangle<float> thumb;
    };
    const std::array<Case, 11> cases {{
        { { 17, 23, 7, 101 }, true, 12, 19, { 17.5f, 11.5f, 7, 20 } },
        { { 17, 23, 8, 101 }, true, 12, 19, { 17.5f, 11.5f, 8, 20 } },
        { { 17, 23, 9, 101 }, true, 12, 19, { 17.5f, 11.5f, 8, 19 } },
        { { 17, 23, 9, 9 }, true, 12, 19, { 17.5f, 11.5f, 9, 20 } },
        { { 17, 23, 101, 9 }, true, 12, 19, { 17.5f, 11.5f, 101, 20 } },
        { { 17, 23, 101, 8 }, false, 12, 19, { 11.5f, 23.5f, 20, 8 } },
        { { 17, 23, 9, 101 }, false, 12, 19, { 11.5f, 23.5f, 19, 100 } },
        { { 17, 23, 8, 101 }, false, 12, 19, { 11.5f, 23.5f, 20, 101 } },
        { { 17, 23, 9, 9 }, false, 12, 19, { 11.5f, 23.5f, 20, 9 } },
        { { 17, 23, 8, 101 }, true, -4, 1, { 17.5f, -4.5f, 8, 2 } },
        { { 17, 23, 8, 101 }, true, 119, 27, { 17.5f, 118.5f, 8, 28 } }
    }};

    for (const auto& entry : cases) {
        CAPTURE(entry.bounds.toString(), entry.vertical, entry.start, entry.size);
        const auto result = ScrollbarPresentation::frame(entry.bounds, entry.vertical, entry.start, entry.size);
        REQUIRE(result.slot == entry.bounds.toFloat());
        REQUIRE(result.thumb == entry.thumb);
        REQUIRE(result.slotColour == juce::Colour::greyLevel(0.09f));
        REQUIRE(result.thumbColour == juce::Colour::greyLevel(0.23f));
        REQUIRE(result.outlineColour == juce::Colours::black);
    }
}

TEST_CASE("Scrollbar nonpositive thumb sizes leave only the original slot", "[scrollbar][presentation]") {
    for (bool vertical : { true, false }) {
        for (int size : { -1, 0 }) {
            const auto result = ScrollbarPresentation::frame({ 7, 11, 8, 101 }, vertical, 23, size);
            REQUIRE(result.thumb == juce::Rectangle<float>());
            REQUIRE(result.slot == juce::Rectangle<float>(7, 11, 8, 101));
        }
    }
}

TEST_CASE("Scrollbar drawing clears black then paints the slot, thumb and one-pixel outline", "[scrollbar][presentation]") {
    juce::Image image(juce::Image::ARGB, 128, 32, true);
    juce::Graphics graphics(image);
    graphics.fillAll(juce::Colours::red);
    const auto frame = ScrollbarPresentation::frame({ 4, 6, 100, 8 }, false, 20, 30);
    ScrollbarPresentation::draw(graphics, frame);

    REQUIRE(image.getPixelAt(0, 0) == juce::Colours::black);
    REQUIRE(image.getPixelAt(10, 5) == juce::Colours::black);
    REQUIRE(image.getPixelAt(10, 10) == juce::Colour::greyLevel(0.09f));
    REQUIRE(image.getPixelAt(10, 14) == juce::Colours::black);
    REQUIRE(image.getPixelAt(25, 10) == juce::Colour::greyLevel(0.23f));
    REQUIRE(image.getPixelAt(19, 10) == juce::Colours::black);
    REQUIRE(image.getPixelAt(20, 10) == juce::Colour::greyLevel(0.23f));
    REQUIRE(image.getPixelAt(50, 10) == juce::Colours::black);
    REQUIRE(image.getPixelAt(25, 6) == juce::Colours::black);
    REQUIRE(image.getPixelAt(25, 14) == juce::Colours::black);

    ScrollbarPresentation::draw(graphics, ScrollbarPresentation::frame({ 4, 6, 100, 8 }, false, 20, 0));
    REQUIRE(image.getPixelAt(25, 10) == juce::Colour::greyLevel(0.09f));
    REQUIRE(image.getPixelAt(19, 10) == juce::Colour::greyLevel(0.09f));
}
