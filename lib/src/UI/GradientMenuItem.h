#pragma once

#include "Midi/CanvasChromePalette.h"

namespace Amaranth::GradientMenu {

struct Choice {
    juce::String id;
    juce::String label;
    juce::Image gradient;
};

inline void paintChoice(juce::Graphics& graphics, juce::Rectangle<int> bounds, const Choice& choice) {
    auto content = bounds.reduced(12, 0);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(13.f);
    graphics.drawText(choice.label, content.removeFromLeft(180), juce::Justification::centredLeft);
    content.removeFromRight(22);
    const auto strip = content.withSizeKeepingCentre(content.getWidth(), 16);
    graphics.drawImage(choice.gradient, strip.toFloat(), juce::RectanglePlacement::stretchToFit);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawRect(strip);
}

class GradientMenuItem final : public juce::PopupMenu::CustomComponent {
public:
    GradientMenuItem(Choice choiceToUse, bool selectedToUse) :
            CustomComponent(true)
        ,   choice(std::move(choiceToUse))
        ,   selected(selectedToUse) {}

    void getIdealSize(int& width, int& height) override {
        width = 430;
        height = 34;
    }

    void paint(juce::Graphics& graphics) override {
        graphics.fillAll(isItemHighlighted() ? CanvasChromePalette::raisedSurface : CanvasChromePalette::surface);
        paintChoice(graphics, getLocalBounds().withTrimmedLeft(20), choice);
        if (selected) {
            graphics.setColour(CanvasChromePalette::text);
            graphics.setFont(14.f);
            graphics.drawText(juce::String::charToString(0x2713), juce::Rectangle<int>(5, 0, 22, getHeight()), juce::Justification::centred);
        }
    }

private:
    Choice choice;
    bool selected {};
};

}
