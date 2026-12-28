#pragma once

#include <App/Doc/PresetFileReader.h>

class MeshLibrary;

// Native file admission only. Ordered application, sparse codec defaults and
// production preparation/activation remain with their existing owners.
namespace CyclePresetAdmission {
    struct Result {
        bool accepted {};
        juce::String error;
    };

    Result inspect(const PresetFileReader::DecodedPreset& input, MeshLibrary& factory);
}
