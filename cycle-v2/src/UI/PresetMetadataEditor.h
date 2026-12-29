#pragma once

#include <JuceHeader.h>

#include <functional>

namespace CycleV2 {

class PresetLibraryIndex;

class PresetMetadataEditor {
public:
    using TagsSaved = std::function<void(const juce::StringArray&)>;
    using TitleSaved = std::function<void(const juce::String&)>;

    static void toggleTag(
            PresetLibraryIndex& index,
            juce::File file,
            juce::StringArray tags,
            const juce::String& tag,
            const std::function<void(const juce::File&, const juce::StringArray&)>& onChanged);
    static void editTags(
            juce::Component& owner,
            const juce::File& file,
            const juce::StringArray& currentTags,
            TagsSaved onSaved);
    static void rename(
            juce::Component& owner,
            const juce::File& file,
            const juce::String& currentTitle,
            TitleSaved onSaved);
};

}
