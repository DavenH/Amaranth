#pragma once

#include <array>

#include "JuceHeader.h"

namespace PopupMenuPresentation {

struct Background {
    juce::Rectangle<int> bounds;
    juce::Colour fill;
    juce::Colour stripe;
    juce::ColourGradient border;
    int stripeStep { 2 };
};

struct Callout {
    juce::Path outline;
    juce::Colour fill { juce::Colour::greyLevel(0.13f).withAlpha(0.8f) };
    juce::Colour ink { juce::Colours::grey.withAlpha(0.8f) };
    float thickness { 1.f };
};

Callout callout(const juce::Path& outline);
void paintCallout(juce::Graphics& graphics, const Callout& frame);

struct Row {
    bool separator {};
    bool highlighted {};
    bool image {};
    bool ticked {};
    bool hasSubMenu {};
    float opacity { 1.f };
    juce::Rectangle<int> highlight;
    juce::Rectangle<int> separatorDark;
    juce::Rectangle<int> separatorLight;
    juce::Rectangle<int> text;
    juce::Rectangle<float> icon;
    juce::Colour highlightInk;
    juce::Colour textInk;
    juce::Colour separatorDarkInk { 0x33000000 };
    juce::Colour separatorLightInk { 0x66ffffff };
    juce::Font font { juce::FontOptions {} };
    juce::Font shortcutFont { juce::FontOptions {} };
    std::array<juce::Point<float>, 3> arrow;
    float tickSize {};
};

Background background(int width, int height, bool horizontal);
juce::Path tickShape(float height);
// Delegate the SDK's mature menu-size calculation with the caller's actual font.
juce::Point<int> idealSize(const juce::String& text, bool separator, int standardHeight, const juce::Font& font);
Row row(const juce::Rectangle<int>& area, bool separator, bool active, bool highlighted,
        bool ticked, bool hasSubMenu, bool hasImage, const juce::Font& font,
        juce::Colour textInk, juce::Colour highlightInk, juce::Colour highlightedTextInk);
void paintBackground(juce::Graphics& graphics, const Background& frame);
void paintRow(juce::Graphics& graphics, const Row& frame, const juce::String& text,
              const juce::String& shortcut, const juce::Drawable* image, const juce::Path& tick);

}
