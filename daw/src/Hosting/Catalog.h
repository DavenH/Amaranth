#pragma once

#include <JuceHeader.h>

namespace Daw {

class Catalog {
public:
    using Completion = std::function<void(juce::String)>;

    explicit Catalog(juce::File cacheFile);
    ~Catalog();

    static bool scanChild(const juce::String& identifier, const juce::File& output);
    void scan(juce::String identifier, Completion done);
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList plugins;

private:
    juce::File cache;
    juce::ThreadPool pool { 1 };
    std::shared_ptr<bool> active { std::make_shared<bool>(true) };
};

class EditorWindow final : public juce::DocumentWindow {
public:
    explicit EditorWindow(juce::AudioPluginInstance& processor);
    void closeButtonPressed() override { setVisible(false); }
};

}
