#pragma once

#include "JuceHeader.h"

namespace FileBrowserPresentation {

juce::Colour headerInk();

// FileBrowserComponent/FileListComponent's existing SDK presentation defaults.
inline constexpr int rowHeight = 22;
inline constexpr int listOutline = 1;

struct Frame {
    juce::Rectangle<int> preview;
    juce::Rectangle<int> path;
    juce::Rectangle<int> up;
    juce::Rectangle<int> list;
    juce::Rectangle<int> filename;
    juce::Rectangle<int> fileLabel;
};

// Active numeric extraction of LookAndFeel_V2::layoutFileBrowserComponent.
Frame frame(int width, int height, bool haveList = true, bool havePreview = false);
juce::Font labelFont();
juce::BorderSize<int> labelBorder();
// Active attached-left Label geometry, measured with the original SDK glyph metrics.
juce::Rectangle<int> attachedLabel(const juce::Rectangle<int>& editor, const juce::String& text);

juce::Path goUpArrow();
juce::Colour goUpArrowInk();
juce::Rectangle<float> goUpImageBounds(int width, int height);

struct Row {
    juce::ColourGradient background;
    juce::Colour filenameInk { juce::Colour::greyLevel(0.65f) };
    juce::Colour detailInk { juce::Colours::grey };
    juce::Rectangle<int> filename;
    juce::Rectangle<int> size;
    juce::Rectangle<int> date;
    float filenameHeight {};
    bool columns {};
};

Row row(int width, int height, bool directory, bool selected, int index);
void paintRow(juce::Graphics& graphics, const Row& row, const juce::String& filename,
              const juce::String& size, const juce::String& date, const juce::Font& detailFont);

}
