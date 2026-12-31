#pragma once

#include <JuceHeader.h>

namespace Daw {

inline juce::String parameterTitle(const juce::AudioProcessorParameter& parameter) {
    const auto title = parameter.getName(100).trim();
    return title.isEmpty() ? "Parameter " + juce::String(parameter.getParameterIndex() + 1) : title;
}

inline juce::String automationLabel(const juce::String& title, const juce::String& plugin) {
    return title + juce::String::fromUTF8("  ·  ") + plugin;
}

inline juce::String automationId(juce::AudioProcessorParameter& parameter) {
    if (parameter.isAutomatable()) {
        if (auto* hosted = dynamic_cast<juce::AudioPluginInstance::HostedParameter*>(&parameter)) {
            return hosted->getParameterID();
        }
    }
    return {};
}

}
