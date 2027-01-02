#pragma once

#include <array>
#include <map>
#include <JuceHeader.h>

namespace Daw {

// A limited receiver accepts expression only on members with a known
// wheel range. Ordinary instruments use the range stored on each note.
struct ExpressionChannels {
    bool limited = false;
    std::array<int, 16> ranges {};
};

struct VoiceTargets {
    bool supported {};
    std::map<int, juce::String> names;
};

juce::var providerRequest(juce::AudioPluginInstance&, const juce::var&);
VoiceTargets voiceTargets(juce::AudioPluginInstance*);

}
