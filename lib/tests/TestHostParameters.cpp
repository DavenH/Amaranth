#include <Audio/CycleHostControls.h>
#include <catch2/catch_test_macros.hpp>

namespace {

struct HostEvents final : juce::AudioProcessorParameter::Listener {
    void parameterValueChanged(int, float value) override { values.push_back(value); }
    void parameterGestureChanged(int, bool started) override { gestures.push_back(started); }

    std::vector<float> values;
    std::vector<bool> gestures;
};

}

TEST_CASE("Host controls separate render, user gesture and silent display updates", "[HostParameters]") {
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioProcessorGraph processor;
    Amaranth::CycleHostControls targets(processor);
    juce::Slider slider;
    slider.setRange(0., 1.);
    slider.setValue(0.25, juce::dontSendNotification);
    float rendered = 0.f;
    int changes = 0;
    HostEvents host;
    Amaranth::HostParameters controls;
    auto& parameter = controls.bind(*targets.width, slider,
            [&](float value) {
                rendered = value;
                ++changes;
            });
    parameter.addListener(&host);
    controls.restore();
    controls.applyBlock();
    REQUIRE(rendered == 0.25f);
    REQUIRE(parameter.getLabel() == "cents");
    REQUIRE(parameter.getText(0.5f, 20).getFloatValue() == 35.f);
    REQUIRE(parameter.getValueForText("17.5 cents") == 0.25f);
    REQUIRE(parameter.getValueForText("100") == 1.f);

    parameter.setValue(0.5f);
    parameter.setValue(0.75f);
    controls.applyBlock();
    controls.applyBlock();
    REQUIRE(changes == 2);
    REQUIRE(rendered == 0.75f);
    REQUIRE(slider.getValue() == 0.25);
    controls.refresh();
    REQUIRE(slider.getValue() == 0.75);
    REQUIRE(host.values.empty());
    REQUIRE(host.gestures.empty());

    {
        juce::Slider::ScopedDragNotification drag(slider);
        slider.setValue(0.5, juce::sendNotificationSync);
        slider.setValue(0.25, juce::sendNotificationSync);
    }
    REQUIRE(host.values == std::vector<float> { 0.5f, 0.25f });
    REQUIRE(host.gestures == std::vector<bool> { true, false });
    controls.applyBlock();
    REQUIRE(rendered == 0.25f);
    slider.setValue(0.125, juce::sendNotificationSync);
    REQUIRE(host.gestures == std::vector<bool> { true, false, true, false });

    parameter.setValue(0.8f);
    slider.setValue(0.625, juce::dontSendNotification);
    controls.restore();
    controls.refresh();
    controls.applyBlock();
    REQUIRE(rendered == 0.625f);
    REQUIRE(host.values.size() == 3);
    parameter.removeListener(&host);
}

TEST_CASE("A shared knob recalls the group value without overwriting the selected voice", "[HostParameters]") {
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioProcessorGraph processor;
    Amaranth::CycleHostControls targets(processor);
    juce::Slider slider;
    slider.setRange(0., 1.);
    slider.setValue(0.25, juce::dontSendNotification);
    bool groupMode = false;
    Amaranth::HostParameters controls;
    auto& parameter = controls.bind(*targets.phase, slider,
            {}, {}, [&] { return groupMode; }, [] { return 0.75f; });
    controls.restore();
    REQUIRE(parameter.getValue() == 0.75f);
    parameter.setValue(0.375f);
    controls.refresh();
    REQUIRE(slider.getValue() == 0.25);
    groupMode = true;
    controls.refresh();
    REQUIRE(slider.getValue() == 0.375);
}
