#include <Audio/HostParameters.h>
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
    auto group = std::make_unique<juce::AudioProcessorParameterGroup>("unison", "Unison", "/");
    juce::Slider slider;
    slider.setRange(0., 1.);
    slider.setValue(0.25, juce::dontSendNotification);
    float rendered = 0.f;
    int changes = 0;
    HostEvents host;
    Amaranth::HostParameters controls;
    auto& parameter = controls.bind(*group, "unison.detune", "Unison Detune", 0.5f, slider,
            [&](float value) {
                rendered = value;
                ++changes;
            }, {}, 70.f, "cents");
    processor.addParameterGroup(std::move(group));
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
