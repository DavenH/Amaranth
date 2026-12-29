#pragma once

#include <JuceHeader.h>

namespace CycleV2 {

struct PresetPackChange {
    juce::File file;
    juce::String before;
    juce::String after;
};

class PresetMetadataStore {
public:
    class PackBatch {
    public:
        juce::Result prepare(const std::vector<PresetPackChange>& changes);
        juce::Result commit();

    private:
        struct Replacement {
            std::unique_ptr<juce::TemporaryFile> staged;
            juce::String original;
            juce::int64 modified;
        };

        std::vector<Replacement> files;
    };

    static juce::StringArray normalize(juce::StringArray tags);
    static bool save(
            const juce::File& file,
            juce::StringArray tags,
            juce::String& error);
    static bool saveTitle(
            const juce::File& file,
            const juce::String& title,
            juce::String& error);
};

}
