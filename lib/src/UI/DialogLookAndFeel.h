#pragma once

#include <JuceHeader.h>
#include <optional>

#include "Midi/CanvasChromePalette.h"

namespace Amaranth {

struct DialogColours {
    juce::Colour surface = CanvasChromePalette::dockSurface;
    juce::Colour field = CanvasChromePalette::insetBackground;
    juce::Colour text = CanvasChromePalette::text;
    juce::Colour border = CanvasChromePalette::border;
    juce::Colour accent = CanvasChromePalette::patternAutomation;
    juce::Colour selection = CanvasChromePalette::areaSelection;
    std::optional<juce::Colour> button;
};

class DialogLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    explicit DialogLookAndFeel(const DialogColours& colours);
    int getAlertWindowButtonHeight() override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
            bool, bool) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    void drawAlertBox(juce::Graphics&, juce::AlertWindow&,
            const juce::Rectangle<int>&, juce::TextLayout&) override;

private:
    const DialogColours colours;
};

class StyledAlertWindow final : public juce::AlertWindow {
public:
    StyledAlertWindow(const juce::String& title, const juce::String& message,
            juce::Component* associated, const DialogColours& colours = {});
    ~StyledAlertWindow() override;

private:
    void visibilityChanged() override;
    DialogLookAndFeel theme;
    bool compact;
};

}
