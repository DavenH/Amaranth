#pragma once

#include <set>

#include "Project/AudioAsset.h"

namespace Daw {

class SampleLibrary {
public:
    explicit SampleLibrary(const juce::File& preferences);

    struct Entry {
        juce::File file;
        juce::String folder;
        juce::String search;
    };

    void scan(juce::File directory);
    bool publish();
    bool scanning() const { return pending != nullptr; }
    bool updateProject(Tree project);
    void favorite(const juce::File& file);
    bool starred(const juce::File& file) const { return stars.count(file) > 0; }
    void filter(int scope, const juce::String& query);
    const juce::File& root() const { return folder; }
    const auto& folders() const { return scopes; }
    const auto& files() const { return matches; }

private:
    struct Index {
        std::atomic<bool> complete { false };
        std::vector<Entry> entries;
        juce::StringArray folders;
    };

    void save() const;
    const juce::File settings;
    juce::File folder;
    std::set<juce::File> stars, projectFiles;
    std::shared_ptr<Index> pending;
    std::vector<Entry> entries, matches;
    juce::StringArray scopes;
    juce::ThreadPool worker { 1 };
};

}
