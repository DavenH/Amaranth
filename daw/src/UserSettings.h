#pragma once

#include <JuceHeader.h>

namespace Daw {

juce::File settingsDirectory(const juce::File& appData);
juce::Result migrateSettings(const juce::File& appData);

}
