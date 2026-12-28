#pragma once

#include "UI/Palette.h"

namespace Daw {

class ParameterControl;

class ParameterEditor final :
        public juce::AudioProcessorEditor
    ,   private juce::Timer {
public:
    ParameterEditor(juce::AudioPluginInstance&, const Theme&, std::function<void()> edited);
    ~ParameterEditor() override;
    void setTheme(const Theme&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct View final : juce::Viewport {
        explicit View(ParameterEditor& editor) : owner(editor) {}
        void visibleAreaChanged(const juce::Rectangle<int>&) override;

        ParameterEditor& owner;
    };

    struct Cell {
        juce::AudioProcessorParameter* parameter;
        juce::Rectangle<int> bounds;
        std::unique_ptr<ParameterControl> control;
    };

    struct Section {
        std::unique_ptr<juce::Label> heading;
        int first;
        int count;
    };

    void addGroup(const juce::AudioProcessorParameterGroup&, const juce::String&);
    int layout(int width);
    void refreshVisible();
    void timerCallback() override;

    const juce::Range<int> midiMappings;
    const std::function<void()> onEdit;
    Theme palette;
    std::unique_ptr<juce::LookAndFeel> style;
    juce::Component grid;
    std::vector<Cell> cells;
    std::vector<Section> sections;
    View viewport { *this };
    juce::TooltipWindow tips { this, 650 };
};

}
