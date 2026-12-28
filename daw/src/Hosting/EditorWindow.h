#pragma once

#include <JuceHeader.h>

namespace Daw {

class EditorWindow final : public juce::DocumentWindow {
public:
    explicit EditorWindow(juce::AudioPluginInstance&, juce::File preferences = {}, bool light = false,
            std::function<void()> edited = {});
    ~EditorWindow() override;
    void setTheme(bool light);
    void closeButtonPressed() override { setVisible(false); }

private:
    class Selector;
    void showEditor(juce::String mode);
    void releaseEditor();

    juce::AudioPluginInstance& processor;
    const juce::File store;
    const juce::String identity;
    const std::function<void()> onEdit;
    Selector* selector = nullptr;
};

}
