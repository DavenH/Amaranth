#pragma once

#include <JuceHeader.h>

#include "Midi/CanvasChromePalette.h"

namespace Amaranth {

class DialogLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    explicit DialogLookAndFeel(juce::Colour selection);
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
            bool, bool) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    void drawAlertBox(juce::Graphics&, juce::AlertWindow&,
            const juce::Rectangle<int>&, juce::TextLayout&) override;

private:
    const juce::Colour focus;
};

class StyledAlertWindow final : public juce::AlertWindow {
public:
    StyledAlertWindow(const juce::String& title, const juce::String& message,
            juce::Component* associated, juce::Colour selection = CanvasChromePalette::areaSelection);
    ~StyledAlertWindow() override;

private:
    DialogLookAndFeel theme;
};

}
