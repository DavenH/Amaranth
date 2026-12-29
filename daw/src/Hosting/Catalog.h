#pragma once

#include <map>

#include <JuceHeader.h>

namespace Daw {

struct PluginBuild {
    static juce::var read(const juce::String& path);
    static juce::String version(const juce::var& build);
    static juce::String label(const juce::var& build);
    static bool differs(const juce::var& saved, const juce::var& current);
};

struct CatalogEntry {
    juce::PluginDescription type;
    juce::var build;
};

class Catalog {
public:
    struct ScanResult {
        int found = 0;
        int failed = 0;
        juce::String error;
    };

    using Completion = std::function<void(ScanResult)>;

    explicit Catalog(juce::File cacheFile);
    ~Catalog();

    static bool scanChild(const juce::String& identifier, const juce::File& output);
    void scan(juce::String identifier, Completion done);
    std::unique_ptr<juce::PluginDescription> lookup(const juce::String& idOrPath) const;
    std::unique_ptr<juce::PluginDescription> resolve(const juce::ValueTree& slot) const;
    std::vector<CatalogEntry> choices() const;
    juce::var identifyLoaded(const juce::String& path, const juce::String& version, const juce::var& disk);
    static void link(juce::ValueTree slot, const juce::PluginDescription& type, juce::UndoManager* undo);
    void recoverMissing(juce::ValueTree project) const;
    static bool canRelink(const juce::PluginDescription& current, const juce::PluginDescription& candidate);

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList plugins;

private:
    std::map<std::pair<juce::String, juce::String>, juce::var> observed;
    juce::File cache;
    juce::ThreadPool pool { 1 };
    std::shared_ptr<bool> active { std::make_shared<bool>(true) };
};

}
