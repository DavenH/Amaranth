#pragma once

#include <array>

#include <UI/Presentation/FileBrowserPresentation.h>

#include "JuceHeader.h"

namespace PresetFileChooserPresentation {

struct Frame {
    juce::Rectangle<int> header;
    juce::Rectangle<int> browser;
    juce::Rectangle<int> detailsTitle;
    // Tags, Author, Pack, then the original hidden Comments slot.
    std::array<juce::Rectangle<int>, 4> editors;
    std::array<juce::Rectangle<int>, 3> labels;
    juce::Rectangle<int> accept;
    juce::Rectangle<int> cancel;
    juce::Rectangle<int> newFolder;
    juce::Rectangle<int> browserBackground;
};

struct Style {
    juce::Colour headerInk { FileBrowserPresentation::headerInk() };
    // Effective AmaranthLookAndFeel::fillResizableWindowBackground, which overrides the constructor colour.
    juce::Colour window { juce::Colours::black };
    juce::Colour browserBackground { juce::Colour::greyLevel(0.03f) };
    juce::Colour editorBackground { juce::Colour::greyLevel(0.13f) };
    juce::Colour text { juce::Colour::greyLevel(0.72f) };
    juce::Colour outline { juce::Colour::greyLevel(0.28f) };
    juce::Colour focusOutline { juce::Colours::orange.withAlpha(0.75f) };
    juce::Colour title { juce::Colour::greyLevel(0.78f) };
    juce::Colour placeholder { juce::Colour::greyLevel(0.4f) };
    juce::Colour pathArrow { juce::Colour::greyLevel(0.56f) };
    juce::Colour listHighlight { juce::Colour::greyLevel(0.22f) };
    juce::Colour listHighlightedText { juce::Colour::greyLevel(0.86f) };
    float editorHeight { 14.f };
    float labelHeight { 15.f };
    float titleHeight { 15.f };
};

Frame frame(int width, int height, float headerHeight);
Style style();
void paintBackground(juce::Graphics& graphics, const Frame& frame, const juce::TextLayout& header,
                     juce::Colour headerInk);

}
