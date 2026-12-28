#include "HostParameters.h"

namespace Amaranth {

HostParameter::HostParameter(const juce::String& id, const juce::String& name, float initial,
        float scale, const juce::String& unit) :
        AudioParameterFloat(juce::ParameterID(id, 1), name, juce::NormalisableRange<float>(0.f, 1.f),
            initial, juce::AudioParameterFloatAttributes().withLabel(unit)
                .withStringFromValueFunction([scale](float value, int) {
                    return juce::String(value * scale, 2);
                })
                .withValueFromStringFunction([scale](const juce::String& text) {
                    return juce::jlimit(0.f, 1.f, text.getFloatValue() / scale);
                })) {}

void HostParameter::restore(float value) {
    static_cast<juce::AudioProcessorParameter&>(*this).setValue(value);
}

struct HostParameters::Binding final : private juce::Slider::Listener {
    Binding(HostParameter& target, juce::Slider& control, Apply applyAudio, Apply display,
            std::function<bool()> predicate) :
            parameter(target)
        ,   slider(control)
        ,   audio(std::move(applyAudio))
        ,   presentation(std::move(display))
        ,   active(std::move(predicate)) {
        slider.addListener(this);
    }

    ~Binding() override {
        slider.removeListener(this);
        sliderDragEnded(&slider);
    }

    bool enabled() const { return !active || active(); }

    void sliderDragStarted(juce::Slider*) override {
        if (!dragging && enabled()) {
            parameter.beginChangeGesture();
            dragging = true;
        }
    }

    void sliderValueChanged(juce::Slider*) override {
        if (!enabled()) {
            return;
        }
        const auto value = (float) slider.getValue();
        if (!dragging) {
            parameter.beginChangeGesture();
        }
        parameter.setValueNotifyingHost(value);
        if (!dragging) {
            parameter.endChangeGesture();
        }
    }

    void sliderDragEnded(juce::Slider*) override {
        if (dragging) {
            parameter.endChangeGesture();
            dragging = false;
        }
    }

    void refresh() {
        if (dragging || !enabled()) {
            return;
        }
        const float value = parameter.get();
        if (value != displayed) {
            displayed = value;
            slider.setValue(value, juce::dontSendNotification);
            if (presentation) {
                presentation(value);
            }
        }
    }

    HostParameter& parameter;
    juce::Slider& slider;
    Apply audio;
    Apply presentation;
    std::function<bool()> active;
    float displayed { -1.f };
    bool dragging {};
};

HostParameters::HostParameters() = default;

HostParameters::~HostParameters() {
    stopTimer();
}

juce::AudioProcessorParameter& HostParameters::bind(
        juce::AudioProcessorParameterGroup& group, const juce::String& id,
        const juce::String& name, float initial, juce::Slider& slider,
        Apply audio, Apply presentation, float scale, const juce::String& unit,
        std::function<bool()> active) {
    auto parameter = std::make_unique<HostParameter>(id, name, initial, scale, unit);
    auto& target = *parameter;
    group.addChild(std::move(parameter));
    bindings.push_back(std::make_unique<Binding>(target, slider, std::move(audio),
            std::move(presentation), std::move(active)));
    return target;
}

void HostParameters::restore() {
    for (auto& binding : bindings) {
        if (binding->enabled()) {
            binding->displayed = (float) binding->slider.getValue();
            binding->parameter.restore(binding->displayed);
        }
    }
    if (!bindings.empty() && !isTimerRunning()) {
        startTimerHz(30);
    }
}

void HostParameters::applyBlock() {
    for (auto& binding : bindings) {
        auto& target = binding->parameter;
        if (target.consumeChange()) {
            binding->audio(target.get());
        }
    }
}

void HostParameters::refresh() {
    for (auto& binding : bindings) {
        binding->refresh();
    }
}

void HostParameters::timerCallback() {
    refresh();
}

}
