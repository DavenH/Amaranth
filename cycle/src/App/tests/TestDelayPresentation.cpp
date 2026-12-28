#include <array>

#include <catch2/catch_test_macros.hpp>

#include "../../Audio/Effects/Delay.h"
#include "../../UI/Presentation/DelayPresentation.h"
#include "../../UI/Presentation/EffectRowPresentation.h"

TEST_CASE("Effect row preserves original title allocation and asymmetric odd-height knob bounds",
          "[cycle][delay][effect-row][presentation]") {
    const auto frame = EffectRowPresentation::frame(305, 61, 40, 50);
    REQUIRE(frame.remaining == juce::Rectangle<int>(0, 0, 251, 61));
    REQUIRE(frame.title == juce::Rectangle<int>(256, 8, 44, 12));
    REQUIRE(frame.enable == juce::Rectangle<int>(276, 32, 24, 24));
    REQUIRE(frame.extraTitle == juce::Rectangle<int>(251, 20, 21, 36));

    auto layout = EffectRowPresentation::knobLayout(frame.remaining, 305, 61, CycDelay::numDelayParams);
    REQUIRE(layout.size == 42);
    REQUIRE(layout.spacing == 6);
    const std::array<juce::Rectangle<int>, 5> expected {{
        { 0, 9, 42, 43 }, { 48, 9, 42, 43 }, { 96, 9, 42, 43 }, { 144, 9, 42, 43 }, { 192, 9, 42, 43 }
    }};
    for (const auto& bounds : expected) {
        REQUIRE(layout.next() == bounds);
    }
    REQUIRE(layout.remaining == juce::Rectangle<int>(240, 9, 11, 43));

    const auto shortRow = EffectRowPresentation::frame(100, 35, 40, 50);
    REQUIRE(shortRow.title == juce::Rectangle<int>(51, 0, 44, 12));
    REQUIRE(shortRow.enable == juce::Rectangle<int>(71, 12, 24, 23));
    const auto narrowRow = EffectRowPresentation::frame(40, 60, 40, 50);
    REQUIRE(narrowRow.remaining.isEmpty());
    REQUIRE(narrowRow.title == juce::Rectangle<int>(0, 8, 35, 12));
}

TEST_CASE("Effect row knob width budgets switch at 250 and strictly above 400",
          "[cycle][delay][effect-row][presentation]") {
    struct Sample {
        int width;
        int size;
        int spacing;
        int top;
        int height;
        int lastX;
    };
    const Sample samples[] {
        { 249, 38, 0, 81, 38, 152 },
        { 250, 35, 3, 82, 36, 152 },
        { 400, 65, 3, 67, 66, 272 },
        { 401, 63, 5, 68, 64, 272 }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.width);
        const auto frame = EffectRowPresentation::frame(sample.width, 200, 40, 50);
        auto layout = EffectRowPresentation::knobLayout(frame.remaining, sample.width, 200, 5);
        REQUIRE(layout.size == sample.size);
        REQUIRE(layout.spacing == sample.spacing);
        std::array<juce::Rectangle<int>, 5> bounds;
        for (auto& knob : bounds) {
            knob = layout.next();
        }
        REQUIRE(bounds.front() == juce::Rectangle<int>(0, sample.top, sample.size, sample.height));
        REQUIRE(bounds.back() == juce::Rectangle<int>(sample.lastX, sample.top, sample.size, sample.height));
    }
}

TEST_CASE("Effect row leaves extra-element regions intact and lays out the caller's remaining rectangle",
          "[cycle][delay][effect-row][presentation]") {
    auto frame = EffectRowPresentation::frame(300, 80, 40, 115);
    REQUIRE(frame.remaining == juce::Rectangle<int>(0, 0, 185, 80));
    REQUIRE(frame.title == juce::Rectangle<int>(251, 14, 44, 12));
    REQUIRE(frame.enable == juce::Rectangle<int>(271, 51, 24, 24));
    REQUIRE(frame.extraTitle == juce::Rectangle<int>(185, 26, 82, 49));

    // The existing Unison extra-right hook reserves controls before knob layout.
    frame.remaining.reduce(0, 22);
    frame.remaining.removeFromRight(66);
    auto layout = EffectRowPresentation::knobLayout(frame.remaining, 300, 80, 4);
    REQUIRE(layout.remaining == juce::Rectangle<int>(0, 28, 119, 24));
    REQUIRE(layout.size == 24);
    REQUIRE(layout.spacing == 4);
    const std::array<juce::Rectangle<int>, 4> expected {{
        { 0, 28, 24, 24 }, { 28, 28, 24, 24 }, { 56, 28, 24, 24 }, { 84, 28, 24, 24 }
    }};
    for (const auto& bounds : expected) {
        REQUIRE(layout.next() == bounds);
    }
}

TEST_CASE("Effect row shares radial backdrop and original name and inset-title paint roles",
          "[cycle][delay][effect-row][presentation]") {
    const auto gradient = EffectRowPresentation::backdrop(300, 61);
    REQUIRE(gradient.bounds == juce::Rectangle<int>(200, 0, 100, 61));
    REQUIRE(gradient.centre == juce::Point<float>(290, 0));
    REQUIRE(gradient.edge == juce::Point<float>(200, 0));
    REQUIRE(gradient.inner == juce::Colour::greyLevel(0.25f));
    REQUIRE(gradient.outer == gradient.inner.withAlpha(0.f));
    REQUIRE(gradient.radial);
    const auto narrow = EffectRowPresentation::backdrop(80, 61);
    REQUIRE(narrow.bounds == juce::Rectangle<int>(0, 0, 80, 61));
    REQUIRE(narrow.centre == juce::Point<float>(70, 0));
    REQUIRE(narrow.edge == juce::Point<float>(0, 0));

    const auto text = EffectRowPresentation::knobName({ 10, 20, 24, 25 }, 31);
    REQUIRE(text.baseline == juce::Point<int>(7, 47));
    REQUIRE(text.shadowOffset == juce::Point<int>(1, 1));
    REQUIRE(text.ink == juce::Colour::greyLevel(0.65f));
    REQUIRE(text.shadowInk == juce::Colour::greyLevel(0.04f));
    REQUIRE(text.fontHeight == 7.4f);

    const auto title = EffectRowPresentation::titleStyle();
    REQUIRE(title.fontHeight == 15.f);
    REQUIRE(title.fontStyle == juce::Font::bold);
    REQUIRE(title.brightInk() == juce::Colour::fromHSV(0.6f, 0.f, 0.35f, 1.f));
    REQUIRE(title.dimInk() == juce::Colours::black);
  #ifdef JUCE_MAC
    REQUIRE(title.insetOffset == juce::Point<float>(-1.f, -1.f));
  #else
    REQUIRE(title.insetOffset == juce::Point<float>(-0.8f, -0.8f));
  #endif
}

TEST_CASE("Delay captions switch independently at 200 and 300 without changing hints or parameter order",
          "[cycle][delay][presentation]") {
    struct Sample {
        int width;
        std::array<const char*, 5> captions;
    };
    const Sample samples[] {
        { 199, { "tm", "fb", "spn #", "spn", "wet" } },
        { 200, { "Time", "Fdbk", "spn #", "Spin", "Wet" } },
        { 299, { "Time", "Fdbk", "spn #", "Spin", "Wet" } },
        { 300, { "Time", "Feedbk", "Spin Len", "Spin", "Wet" } }
    };
    const char* hints[] { "Delay time", "Feedback", "Spin revolution length", "Spin Amount", "Wet Amount" };
    for (const auto& sample : samples) {
        for (int index = 0; index < CycDelay::numDelayParams; ++index) {
            CAPTURE(sample.width, index);
            const auto spec = DelayPresentation::knob(index, sample.width);
            REQUIRE(spec.caption == sample.captions[index]);
            REQUIRE(spec.hint == hints[index]);
        }
    }
    for (int index : { -1, int(CycDelay::numDelayParams) }) {
        auto invalid = DelayPresentation::knob(index, 300);
        REQUIRE(invalid.caption.isEmpty());
        REQUIRE(invalid.hint.isEmpty());
        REQUIRE(invalid.displayText(0.5).isEmpty());
        REQUIRE(invalid.description(0.5).isEmpty());
    }
}

TEST_CASE("Delay formatting retains the original time floor units spin-length display and scalar precision",
          "[cycle][delay][console][presentation]") {
    struct Sample {
        int index;
        double value;
        const char* display;
        const char* console;
    };
    const Sample samples[] {
        { CycDelay::Time, 0.0, "0.1", "0.1 beats" },
        { CycDelay::Time, 0.149, "0.1", "0.1 beats" },
        { CycDelay::Time, 0.15, "0.1", "0.1 beats" },
        { CycDelay::Time, 0.2, "0.2", "0.2 beats" },
        { CycDelay::Time, 0.5, "1.0", "1.0 beats" },
        { CycDelay::Time, 1.0, "4.0", "4.0 beats" },
        { CycDelay::SpinIters, 0.0, "1", "1" },
        { CycDelay::SpinIters, double(0.2f), "1", "1" },
        { CycDelay::SpinIters, 0.4, "1", "1" },
        { CycDelay::SpinIters, 0.41, "2", "2" },
        { CycDelay::SpinIters, 0.5, "3", "3" },
        { CycDelay::SpinIters, 0.9, "9", "9" },
        { CycDelay::SpinIters, 1.0, "12", "12" }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.index, sample.value);
        auto spec = DelayPresentation::knob(sample.index, 300);
        REQUIRE(spec.display.toString(sample.value) == sample.display);
        REQUIRE(spec.console.toString(sample.value) == sample.console);
        REQUIRE(spec.displayText(sample.value) == sample.display);
        REQUIRE(spec.consoleText(sample.value) == sample.console);
        REQUIRE(spec.description(sample.value) == juce::String(sample.console) + " - " + spec.hint);
    }
    for (int index : { CycDelay::Feedback, CycDelay::Spin, CycDelay::Wet }) {
        CAPTURE(index);
        auto spec = DelayPresentation::knob(index, 199);
        REQUIRE(spec.displayText(0.0) == "0.0");
        REQUIRE(spec.consoleText(0.0) == "0.00");
        REQUIRE(spec.displayText(0.26) == "0.3");
        REQUIRE(spec.consoleText(0.26) == "0.26");
        REQUIRE(spec.displayText(0.5) == "0.5");
        REQUIRE(spec.consoleText(0.5) == "0.50");
        REQUIRE(spec.displayText(1.0) == "1.0");
        REQUIRE(spec.consoleText(1.0) == "1.00");
    }
}
