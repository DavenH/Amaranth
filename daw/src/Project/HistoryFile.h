#pragma once

#include <JuceHeader.h>

namespace Daw::HistoryFile {

juce::String digest(const juce::String&);
juce::File directory(const juce::File& library, const juce::String& projectId);
juce::Result read(const juce::File&, juce::var& document, juce::String& generation, int limit);
juce::Result publish(const juce::File&, const juce::var& document, juce::String& generation, int limit);

}
