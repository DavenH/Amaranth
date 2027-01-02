#pragma once

#include "Hosting/VoiceTargets.h"

namespace Daw {

ExpressionChannels flStudioChannels(const juce::MemoryBlock* state);
bool loadFlStudioVoice(juce::AudioPluginInstance& plugin, const juce::MemoryBlock& project);

}
