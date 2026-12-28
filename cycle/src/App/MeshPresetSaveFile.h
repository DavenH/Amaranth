#pragma once

#include "JuceHeader.h"

class Savable;

namespace MeshPresetSaveFile {

struct Location {
    juce::File directory;
    juce::File file;
    juce::String folder;
    juce::String filename;
    bool hasName {};
};

enum class Result { Saved, EmptyName, DirectoryFailed, WriteFailed };

struct Outcome {
    bool accepted {};
    juce::String error;
    juce::File file;
    explicit operator bool() const { return accepted; }
};

juce::String formatFolder(const juce::String& folder);
juce::String formatFilename(const juce::String& name, const juce::String& extension);
// Original SaveItem rules: preserve raw text, append the platform separator and
// case-sensitive extension only when absent, and reject whitespace-only names.
Location locate(const juce::String& basePath, const juce::String& folder,
                const juce::String& name, const juce::String& extension);
Result save(const Location& location, const Savable& mesh);
juce::String errorMessage(Result result);

}
