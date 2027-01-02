#pragma once

#include <JuceHeader.h>

namespace Inlay {

inline juce::ValueTree patchState(const juce::String& name) {
    return juce::ValueTree("Inlay", { { "name", name } });
}

// An untrimmed external reference may not have a known frame count yet.
inline juce::ValueTree zoneState(const juce::File& file, int root, int low, int high, juce::Range<int> velocities) {
    return juce::ValueTree("Zone", { { "file", file.getFullPathName() }, { "root", root },
            { "low", low }, { "high", high }, { "velocity", velocities.getEnd() - 1 },
            { "velocityMin", velocities.getStart() }, { "velocityMax", velocities.getEnd() - 1 },
            { "pitch", -1.f }, { "end", 0 } });
}

}
