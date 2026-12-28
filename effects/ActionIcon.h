#pragma once

#include <JuceHeader.h>

namespace Effects {

class ActionIcon final : public juce::Button {
public:
    ActionIcon(juce::String name, const char* svg) :
            juce::Button(name) {
        setTitle(name);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        if (auto xml = juce::parseXML(svg)) {
            artwork = juce::Drawable::createFromSVG(*xml);
        }
        jassert(artwork);
    }

    void paintButton(juce::Graphics& g, bool hover, bool down) override {
        const auto bounds = getLocalBounds().toFloat();
        const bool active = getToggleState();
        if (hover || down || hasKeyboardFocus(false)) {
            g.setColour(juce::Colours::white.withAlpha(down ? 0.16f : 0.08f));
            g.fillRect(bounds);
        }
        if (artwork) {
            const float opacity = getClickingTogglesState() && !active && !hover ? 0.55f : 1.f;
            artwork->drawWithin(g, bounds.withSizeKeepingCentre(22, 22),
                    juce::RectanglePlacement::centred, isEnabled() ? opacity : 0.32f);
        }
        if (active) {
            g.setColour(juce::Colour(0xffefa56b));
            g.fillRect(bounds.withSizeKeepingCentre(16, 2).withY(bounds.getBottom() - 2));
        }
    }

private:
    std::unique_ptr<juce::Drawable> artwork;
};

}
