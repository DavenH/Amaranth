#pragma once

#include <set>

#include "Project/AudioAsset.h"

namespace Daw {

class SampleLibrary {
public:
    explicit SampleLibrary(const juce::File& preferences, int pageSize = 100000);
    ~SampleLibrary();

    struct Entry {
        juce::File file;
        juce::String name, folder, search;
    };

    void scan(juce::File directory);
    void cancel();
    void resume();
    bool publish();
    bool scanning() const { return pending != nullptr; }
    bool paused() const { return cursor != nullptr; }
    int found() const;
    bool updateProject(Tree project);
    bool inProject(const juce::File& file) const { return projectFiles.count(file) > 0; }
    void favorite(const juce::File& file);
    bool starred(const juce::File& file) const { return stars.count(file) > 0; }
    bool updateFormats(int first, int count);
    juce::String format(const juce::File& file) const;
    juce::String name(const juce::File& file) const;
    static constexpr int containingFolder = -2;
    void filter(int scope, const juce::String& query, const juce::File& selection = {});
    bool publishFilter();
    bool searching() const { return query != nullptr; }
    int selectedRow() const { return results ? results->selected : -1; }
    int selectedScope() const { return results ? results->scope : 0; }
    int size() const;
    const Entry& at(int row) const;
    const juce::File& root() const { return folder; }
    const auto& folders() const { return index->folders; }
    int folderCount(int row) const { return index->counts[row]; }

private:
    struct Index {
        int scopeFor(const juce::File& file) const;
        std::vector<Entry> entries;
        juce::StringArray folders;
        std::vector<int> counts;
    };
    struct Scan {
        std::atomic<bool> complete { false }, cancelled { false };
        std::atomic<int> count { 0 };
        std::unique_ptr<juce::RangedDirectoryIterator> next;
        std::shared_ptr<Index> data;
        void run(const juce::File&, const Index&, int limit);
    };
    struct Results {
        std::atomic<bool> complete { false };
        std::shared_ptr<const Index> data;
        std::vector<int> rows;
        bool all = false;
        int scope = 0;
        int selected = -1;
    };
    struct Formats {
        std::atomic<bool> complete { false };
        std::map<juce::File, juce::String> values;
    };

    void save() const;
    void startPage();
    std::shared_ptr<Formats> probing;
    std::map<juce::File, juce::String> formats;
    const juce::File settings;
    const int pageSize;
    juce::File folder;
    std::set<juce::File> stars, projectFiles;
    std::shared_ptr<Scan> pending;
    std::unique_ptr<juce::RangedDirectoryIterator> cursor;
    std::shared_ptr<Index> index = std::make_shared<Index>();
    std::shared_ptr<Results> results, query;
    juce::ThreadPool scanner { 1 }, worker { 1 };
};

}
