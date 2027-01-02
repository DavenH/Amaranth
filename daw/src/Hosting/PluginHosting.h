#pragma once

#include <JuceHeader.h>

namespace Daw {

inline constexpr auto flIdentifier = "AudioUnit:Synths/aumu,BNDL,FLAU";

struct HostingRule {
    bool isolated = false;
    juce::File flApplication;
    juce::String error;
};

HostingRule hostingRule(const juce::PluginDescription&, const juce::File& settings);
juce::File hostingSettingsFile();
void initialiseHostingSettings();

class IsolatedPlugin {
public:
    virtual ~IsolatedPlugin() = default;
    virtual bool failed() const = 0;
    virtual void showEditor(bool open) = 0;
    virtual int processId() const = 0;
    virtual int underruns() const = 0;

    static IsolatedPlugin* from(juce::AudioPluginInstance* plugin) {
        return dynamic_cast<IsolatedPlugin*>(plugin);
    }
};

class PluginLoader final : private juce::Timer {
public:
    using Completion = std::function<void(std::unique_ptr<juce::AudioPluginInstance>, const juce::String&)>;

    PluginLoader();
    ~PluginLoader() override;
    void load(juce::AudioPluginFormatManager&, const juce::PluginDescription&, juce::ValueTree slot,
            double rate, int block, bool offline, Completion);

private:
    void timerCallback() override;
    struct Launch;
    std::unique_ptr<Launch> pending;
};

class PluginWorker {
public:
    virtual ~PluginWorker() = default;
    static std::unique_ptr<PluginWorker> start(const juce::File& directory);
};

}
