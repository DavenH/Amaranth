#pragma once

#include <JuceHeader.h>

#include "UI/Palette.h"

namespace Daw {

class ParameterControl final : public juce::Component {
public:
    ParameterControl(juce::AudioProcessorParameter&, std::function<void()> edited);
    ~ParameterControl() override;
    void setTheme(const Theme&);
    void refresh();
    void resized() override;

private:
    void configureKnob();
    void configureField();
    void configureChoices(int steps);
    void commitText();
    void write(float value);
    void endGesture();

    juce::AudioProcessorParameter& parameter;
    const std::function<void()> onEdit;
    juce::Label name;
    juce::Label unit;
    juce::TextEditor field;
    std::unique_ptr<juce::Slider> knob;
    std::unique_ptr<juce::ComboBox> choice;
    std::unique_ptr<juce::TextButton> toggle;
    float displayed = -1.f;
    bool dragging = false;
};

}
