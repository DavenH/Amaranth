#pragma once

#include <set>

#include <App/Doc/PresetCatalog.h>

struct CyclePresetBrowserPreferences {
    bool fileExists = false;
    PresetCatalogPreferences catalog;
    std::set<int> downloaded;
};

// Shared with Directories and PresetPage. Reading browser locations/preferences
// neither creates content directories nor changes the document or Settings.
class CyclePresetBrowserSettings final {
public:
    static juce::String contentDirectory(const juce::String& configured);
    static juce::String presetDirectory(const juce::String& content);
    static juce::String userPresetDirectory(const juce::String& content);
    static juce::String repositoryPresetDirectory();
    static juce::StringArray presetSearchDirectories(const juce::String& content);
    static juce::File preferencesFile();
    static CyclePresetBrowserPreferences readPreferences(const juce::File& file);
};
