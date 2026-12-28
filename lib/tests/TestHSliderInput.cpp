#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/HSliderInput.h>

namespace {

juce::MouseEvent wheelEvent(juce::Component& component, juce::int64 time) {
    const juce::Point<float> position(20.f, 6.f);
    return { juce::Desktop::getInstance().getMainMouseSource(), position, {},
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(time),
             position, juce::Time(time), 0, false };
}

}

TEST_CASE("Shared linear HSlider wheel values match the actual JUCE Slider across mapped ranges and intervals",
          "[hslider][input][wheel][juce-reference]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const std::array<juce::NormalisableRange<double>, 4> ranges {{
        { 0.0, 1.0, 0.025 }, { 0.0, 1.0, 0.0 }, { -2.0, 3.0, 0.05 }, { 0.0, 1.0, 0.025, 0.5 }
    }};
    const juce::MouseWheelDetails wheels[] {
        { 0.f, 50.f / 256.f, false, false, false },
        { 0.f, 25.f / 256.f, false, false, false },
        { 0.f, -25.f / 256.f, false, false, false },
        { 0.f, 50.f / 256.f, true, false, false },
        { 25.f / 256.f, 0.f, false, false, false },
        { -25.f / 256.f, 0.f, true, false, false },
        { 0.1f, 0.1f, false, true, true },
        { -0.8f, 0.1f, false, true, false },
        { 0.f, 0.f, false, false, false }
    };
    juce::int64 time = 100;
    for (const auto& range : ranges) {
        for (const auto style : { juce::Slider::LinearHorizontal, juce::Slider::LinearVertical }) {
            juce::Slider original(style, juce::Slider::NoTextBox);
            original.setNormalisableRange(range);
            for (double proportion : { 0.0, 0.01, 0.5, 0.99, 1.0 }) {
                for (const auto& wheel : wheels) {
                    original.setValue(range.convertFrom0to1(proportion), juce::dontSendNotification);
                    const auto expected = HSliderInput::wheelValue(original.getValue(), original.getNormalisableRange(),
                                                                  wheel.deltaX, wheel.deltaY, wheel.isReversed);
                    original.mouseWheelMove(wheelEvent(original, ++time), wheel);
                    CAPTURE(range.start, range.end, range.interval, range.skew, proportion,
                            wheel.deltaX, wheel.deltaY, wheel.isReversed);
                    REQUIRE(expected == original.getValue());
                }
            }
        }
    }
    const juce::NormalisableRange<double> sourceRange(0.0, 1.0, 0.025);
    REQUIRE(HSliderInput::wheelValue(0.5, sourceRange, 0.f, 25.f / 256.f, false) == Catch::Approx(0.525));
    REQUIRE(HSliderInput::wheelValue(0.5, sourceRange, 0.f, -25.f / 256.f, false) == Catch::Approx(0.475));
}
