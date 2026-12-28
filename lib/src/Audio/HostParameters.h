#pragma once

#include "JuceHeader.h"

namespace Amaranth {

// Slider values and audio targets use the product's normalized knob position.
// Measurement units are applied only at the host boundary.
class HostParameter final : public juce::AudioParameterFloat {
public:
    HostParameter(const juce::String& id, const juce::String& name, float initial,
            float scale = 100.f, const juce::String& unit = "%");
    bool consumeChange() noexcept { return changed.exchange(false, std::memory_order_acquire); }
    void restore(float value);

private:
    void valueChanged(float) override { changed.store(true, std::memory_order_release); }

    std::atomic<bool> changed { true };
};

class HostParameters final : private juce::Timer {
public:
    using Apply = std::function<void(float)>;

    HostParameters();
    ~HostParameters() override;

    juce::AudioProcessorParameter& bind(
            juce::AudioProcessorParameterGroup& group, const juce::String& id,
            const juce::String& name, float initial, juce::Slider& slider,
            Apply audio, Apply presentation = {}, float scale = 100.f,
            const juce::String& unit = "%", std::function<bool()> active = {});
    void restore();
    void applyBlock();
    void refresh();

private:
    struct Binding;
    void timerCallback() override;

    std::vector<std::unique_ptr<Binding>> bindings;
};

}
