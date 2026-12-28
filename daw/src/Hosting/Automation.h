#pragma once

#include <JuceHeader.h>

namespace Daw {

inline juce::String automationId(juce::AudioProcessorParameter& parameter) {
    if (parameter.isAutomatable()) {
        if (auto* hosted = dynamic_cast<juce::AudioPluginInstance::HostedParameter*>(&parameter)) {
            return hosted->getParameterID();
        }
    }
    return {};
}

}
