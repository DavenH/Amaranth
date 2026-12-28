#pragma once

#include "JuceHeader.h"

namespace IconButtonPresentation {

inline constexpr int cellSize = 24;

enum class EffectKind { None, Shadow, Hover, Pressed, Pending };

struct Effect {
    EffectKind kind { EffectKind::None };
    float radius {};
    juce::Colour colour;
    juce::Point<int> offset;
    float opacity {};
};

struct Input {
    int width {};
    int height {};
    int imageWidth { cellSize };
    int imageHeight { cellSize };
    bool applicable { true };
    bool highlit {};
    bool powered {};
    bool mouseOver {};
    bool buttonDown {};
    int pendingCount {};
};

struct Highlight {
    bool visible {};
    juce::Rectangle<float> bounds;
    float cornerRadius {};
    juce::Colour inner;
    juce::Point<float> centre;
    juce::Colour outer;
    juce::Point<float> edge;
    float opacity {};
};

struct Sprite {
    juce::Rectangle<int> bounds;
    float opacity {};
};

struct Power {
    bool visible {};
    juce::Rectangle<int> bounds;
    juce::Colour ink;
};

struct Result {
    const Highlight highlight;
    const Effect effect;
    const Sprite image;
    const Power power;
};

struct Outline {
    const juce::Path path;
    const juce::Point<float> translation;
    const float thickness {};
    const juce::Colour ink;
};

Effect effectStyle(EffectKind kind);
Result calculate(const Input& input);
Outline outline(int width, int height);
juce::Path outlineFill(const Outline& outline);
juce::Rectangle<int> atlasCell(int column, int row);

// These products describe the base IconButton only. TwoStateButton has a different
// component-centred paint override and a separate toggle/message owner; neither is approximated here.

}
