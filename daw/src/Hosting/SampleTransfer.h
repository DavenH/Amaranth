#pragma once

#include <JuceHeader.h>

namespace Daw {

bool supportsSampleImport(juce::AudioPluginInstance&);
bool stageSample(juce::AudioPluginInstance&, const juce::File&, juce::Range<int>);
void setSampleEditorTheme(juce::AudioPluginInstance&, bool light);

}
