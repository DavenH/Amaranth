#pragma once

#include <JuceHeader.h>

namespace Daw {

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
    static bool canRelink(const juce::PluginDescription& current, const juce::PluginDescription& candidate);

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList plugins;

private:
    juce::File cache;
    juce::ThreadPool pool { 1 };
    std::shared_ptr<bool> active { std::make_shared<bool>(true) };
};

}
