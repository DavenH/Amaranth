#pragma once

#include "UI/PresetLibraryIndex.h"

namespace CycleV2 {

class PresetStepper final : public juce::Component {
public:
    PresetStepper();
    void configure(std::vector<juce::File> roots,
            std::function<void(const juce::File&)> open, juce::String hostName);
    void setCurrent(const juce::File& file, const juce::String& title, bool dirty);
    void resized() override;
    void paint(juce::Graphics&) override;

    std::function<void()> onBrowse;

private:
    class Control final : public juce::Button {
    public:
        Control(const juce::String& id, const juce::String& name, int direction);
        void paintButton(juce::Graphics&, bool hovered, bool down) override;
        const int step;
    };

    void advance(int direction);
    void showMenu();
    Control previous { "preset.previous", "Previous preset", -1 };
    Control name { "preset.name", "Browse presets", 0 };
    Control next { "preset.next", "Next preset", 1 };
    juce::File current;
    juce::String hostName;
    juce::String currentTitle;
    bool modified {};
    std::function<void(const juce::File&)> onOpen;
    std::vector<PresetLibraryRecord> presets;
    std::unique_ptr<PresetLibraryIndex> index;
};

}
