#pragma once

#include <map>
#include <JuceHeader.h>

namespace Daw {

struct VoiceTargets {
    bool supported {};
    std::map<int, juce::String> names;
};

juce::var providerRequest(juce::AudioPluginInstance&, const juce::var&);
VoiceTargets voiceTargets(juce::AudioPluginInstance*);

}
