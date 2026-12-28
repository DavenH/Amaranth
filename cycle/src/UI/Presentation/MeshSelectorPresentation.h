#pragma once

#include <vector>

#include "JuceHeader.h"

namespace MeshSelectorPresentation {

struct Metrics {
    int fileWidth { 200 };
    int fileHeight { 30 };
    int standardHeight { 24 };
    int border { 2 };
};

Metrics metrics();

struct Command {
    int id {};
    juce::String label;
    const char* key {};
    bool enabled {};
};

std::vector<Command> commands(bool doubleApplicable, bool pasteApplicable);

struct SaveFrame {
    juce::Rectangle<int> folderLabel;
    juce::Rectangle<int> nameLabel;
    juce::Rectangle<int> folderEditor;
    juce::Rectangle<int> nameEditor;
    juce::Rectangle<int> saveButton;
};

SaveFrame saveFrame(int width, int height);

struct SaveStyle {
    int border { 20 };
    // CallOutBox positions with its default 16px arrow before MeshSelector sets 8px.
    float placementInset { 4.f };
    float bodyGap { 4.5f };
    float cornerSize { 9.f };
    float arrowWidth { 8.f * 0.7f };
    float captionHeight { 7.4f };
    float editorHeight { 15.f };
    juce::Colour captionInk { juce::Colour::greyLevel(0.75f) };
    juce::Colour shadowInk { juce::Colour::greyLevel(0.04f) };
    juce::Colour editorInk { juce::Colour::greyLevel(0.95f) };
    juce::Colour editingInk { juce::Colour::greyLevel(0.64f) };
    juce::Colour editorOutline { 180, 190, 240 };
    juce::Colour editingOutline { juce::Colours::orange };
};

SaveStyle saveStyle();
juce::Path saveOutline(int width, int height, juce::Point<float> target);

struct Row {
    bool hovered {};
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> text;
    juce::Colour fill;
    juce::Colour ink;
    float fontHeight { 16.f };
};

Row row(int width, int height, bool hovered);
void paintRow(juce::Graphics& graphics, const Row& frame, const juce::String& name);

}
