#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/SingletonRepo.h>
#include <UI/AmaranthLookAndFeel.h>
#include <UI/Presentation/HSliderPresentation.h>
#include <UI/Presentation/MorphPanelPresentation.h>
#include <UI/Presentation/OscillatorPanelPresentation.h>

#include "../../UI/Widgets/HSlider.h"

namespace {

struct WheelTrace final : juce::Slider::Listener {
    void sliderDragStarted(juce::Slider* slider) override { events.push_back({ 0, slider->getValue() }); }
    void sliderValueChanged(juce::Slider* slider) override { events.push_back({ 1, slider->getValue() }); }
    void sliderDragEnded(juce::Slider* slider) override { events.push_back({ 2, slider->getValue() }); }

    std::vector<std::pair<int, double>> events;
};

juce::MouseEvent wheelEvent(juce::Component& component, juce::int64 time, juce::ModifierKeys modifiers = {}) {
    const juce::Point<float> position(20.f, 6.f);
    return { juce::Desktop::getInstance().getMainMouseSource(), position, modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(time),
             position, juce::Time(time), 0, false };
}

}

TEST_CASE("HSlider shared wheel delegation retains actual JUCE drag ordering duplicate suppression and input guards",
          "[cycle][hslider][input][wheel][juce-reference]") {
    juce::ScopedJuceInitialiser_GUI gui;
    SingletonRepo repo;
    HSlider actual(&repo, "pan", "Layer pan");
    juce::Slider original(juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
    WheelTrace actualTrace;
    WheelTrace originalTrace;
    actual.addListener(&actualTrace);
    original.addListener(&originalTrace);
    for (auto* slider : { static_cast<juce::Slider*>(&actual), &original }) {
        slider->setRange(0.0, 1.0, 0.025);
        slider->setValue(0.5, juce::dontSendNotification);
    }
    const juce::MouseWheelDetails wheel { 0.f, 25.f / 256.f, false, false, false };
    const auto apply = [&](juce::int64 time, juce::ModifierKeys modifiers = {}) {
        original.mouseWheelMove(wheelEvent(original, time, modifiers), wheel);
        actual.mouseWheelMove(wheelEvent(actual, time, modifiers), wheel);
        REQUIRE(actual.getValue() == original.getValue());
        REQUIRE(actualTrace.events == originalTrace.events);
    };
    apply(100);
    REQUIRE(actual.getValue() == 0.525);
    REQUIRE(actualTrace.events.size() == 3);
    REQUIRE(actualTrace.events[0] == (std::pair<int, double> { 0, 0.5 }));
    REQUIRE(actualTrace.events[1] == (std::pair<int, double> { 1, 0.525 }));
    REQUIRE(actualTrace.events[2] == (std::pair<int, double> { 2, 0.525 }));
    apply(100);
    apply(101, juce::ModifierKeys::leftButtonModifier);
    apply(101);
    actual.setScrollWheelEnabled(false);
    original.setScrollWheelEnabled(false);
    apply(102);
    actual.setScrollWheelEnabled(true);
    original.setScrollWheelEnabled(true);
    apply(102);
    actual.setEnabled(false);
    original.setEnabled(false);
    apply(103);
    actual.setEnabled(true);
    original.setEnabled(true);
    apply(103);
    actual.setValue(1.0, juce::dontSendNotification);
    original.setValue(1.0, juce::dontSendNotification);
    apply(104);
    actual.removeListener(&actualTrace);
    original.removeListener(&originalTrace);
}

TEST_CASE("Shared slider input inset matches real HSlider value positions without changing its paint footprint",
          "[cycle][hslider][input][presentation]") {
    juce::ScopedJuceInitialiser_GUI gui;
    SingletonRepo repo;
    AmaranthLookAndFeel lookAndFeel(&repo, false);
    struct Sample {
        int width;
        int height;
        bool horizontal;
        int inset;
    };
    const Sample samples[] {
        { 222, 22, true, 9 },
        { 28, 171, false, 9 },
        { 222, 13, true, 8 },
        { 13, 171, false, 8 }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.width, sample.height, sample.horizontal);
        HSlider slider(&repo, "", "", sample.horizontal);
        slider.setLookAndFeel(&lookAndFeel);
        slider.setRange(0.0, 1.0);
        slider.setSize(sample.width, sample.height);
        const int inset = HSliderPresentation::inputInset(sample.width, sample.height);
        REQUIRE(inset == sample.inset);
        const float start = slider.getPositionOfValue(sample.horizontal ? 0.0 : 1.0);
        const float end = slider.getPositionOfValue(sample.horizontal ? 1.0 : 0.0);
        REQUIRE(start == inset);
        REQUIRE(end == (sample.horizontal ? sample.width : sample.height) - inset);
        slider.setValue(0.25, juce::dontSendNotification);
        const int paintPosition = sample.horizontal ? int(sample.width * 0.25) : int(sample.height * 0.75);
        REQUIRE(slider.getSliderPosition() == paintPosition);
        REQUIRE(slider.getPositionOfValue(0.25) != paintPosition);
        slider.setLookAndFeel(nullptr);
    }
}

TEST_CASE("Original oscillator console text retains its StringFunction units rounding and mapped-value power",
          "[cycle][oscillator-panel][console][presentation]") {
    struct Sample {
        int index;
        double value;
        const char* description;
    };
    const Sample samples[] {
        { 0, 0.0, "-18.0 dB - Volume" },
        { 0, 0.5, "0.0 dB - Volume" },
        { 0, 1.0, "18.0 dB - Volume" },
        { 1, 0.125, "-1 octaves - Octave" },
        { 1, 0.375, "0 octaves - Octave" },
        { 1, 0.625, "1 octaves - Octave" },
        { 1, 0.875, "2 octaves - Octave" },
        { 2, 0.375, "0 seconds - Duration" },
        { 2, 0.5, "1 seconds - Duration" },
        { 2, 0.625, "7 seconds - Duration" },
        { 2, 1.0, "79 seconds - Duration" }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.index, sample.value);
        REQUIRE(OscillatorPanelPresentation::description(sample.index, sample.value) == sample.description);
    }
    REQUIRE(OscillatorPanelPresentation::valueFormat(0).toString(0.5) == "0.0");
    REQUIRE(OscillatorPanelPresentation::valueFormat(2).toString(1.0) == "79");
    REQUIRE(OscillatorPanelPresentation::description(-1, 0.5).isEmpty());
    REQUIRE(OscillatorPanelPresentation::description(3, 0.5).isEmpty());
}

TEST_CASE("Original morph console text keeps two decimals except the default one-decimal pan",
          "[cycle][morph][console][presentation]") {
    REQUIRE(MorphPanelPresentation::description(0, 0.123456) == "0.12 - Time range view position");
    REQUIRE(MorphPanelPresentation::description(1, 0.5) == "0.50 - Red range view position");
    REQUIRE(MorphPanelPresentation::description(2, 1.0) == "1.00 - Blue range view position");
    REQUIRE(MorphPanelPresentation::description(3, 0.26) == "0.3 - Pan view position (0 = left, 1 = right)");
    REQUIRE(MorphPanelPresentation::description(-1, 0.5).isEmpty());
    REQUIRE(MorphPanelPresentation::description(4, 0.5).isEmpty());
}
