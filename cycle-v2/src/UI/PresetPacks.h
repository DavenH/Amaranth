#pragma once

#include <JuceHeader.h>

#include <optional>

#include "UI/PresetLibraryIndex.h"

namespace CycleV2 {

class PresetPacks {
public:
    struct Edit {
        juce::StringArray paths;
        std::vector<PresetPackChange> changes;
        juce::String from;
        juce::String to;
        juce::String message;
    };

    explicit PresetPacks(const std::vector<PresetLibraryRecord>& records,
            juce::PropertySet* settings = nullptr);
    ~PresetPacks();

    static bool contains(const juce::String& parent, const juce::String& path);
    static bool isRoot(const juce::String& path);
    juce::StringArray paths() const;
    bool canRemove(const juce::String& path) const;
    bool busy() const { return saving; }
    bool canUndo() const { return previous.has_value() && !saving; }

    juce::Result assign(const juce::File& file, const juce::String& destination);
    juce::Result create(const juce::String& parent, const juce::String& name,
            const juce::File& assignFile = {});
    juce::Result relocate(const juce::String& path, const juce::String& parent, const juce::String& name);
    juce::Result remove(const juce::String& path);
    juce::Result undo();

    std::function<void(const Edit&)> onSaved;
    std::function<void(const juce::String&)> onError;

private:
    juce::Result validate(const juce::String& parent, const juce::String& name,
            const juce::String& source = {}) const;
    juce::Result assignTo(Edit edit, const juce::File& file, const juce::String& destination);
    juce::Result submit(Edit edit, bool undoing = false);
    void publish(const Edit& edit, bool undoing);

    const std::vector<PresetLibraryRecord>& library;
    juce::PropertySet* properties;
    juce::StringArray catalog;
    std::optional<Edit> previous;
    bool saving {};
    juce::ThreadPool writer { 1 };

    JUCE_DECLARE_WEAK_REFERENCEABLE(PresetPacks)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetPacks)
};

}
