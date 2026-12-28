#pragma once

#include <array>

#include "JuceHeader.h"

namespace HSliderPresentation {

// This is the legacy JUCE height, not a Qt pixelSize/pointSize conversion.
// Backends measure their native font, then truncate its advance before layout.
inline constexpr float labelMetricHeight = 7.4f;

juce::Colour defaultColour();

struct Input {
    int width {};
    int height {};
    bool horizontal { true };
    double value {};
    double maximum { 1.0 };
    juce::Colour colour { defaultColour() };
    bool enabled { true };
    bool feedbackVisible {};
    float feedbackValue {};
    int labelWidth {};
};

enum class Asset { Blackground };

struct Scanlines {
    bool horizontal {};
    int count {};
    int spacing {};
    float length {};
    juce::Colour ink;
};

struct Background {
    const bool visible {};
    const Asset asset { Asset::Blackground };
    const juce::Rectangle<int> bounds;
    const Scanlines scanlines;
};

struct GradientStop {
    double position {};
    juce::Colour colour;
};

struct Fill {
    juce::Rectangle<int> bounds;
    juce::Point<float> gradientStart;
    juce::Point<float> gradientEnd;
    std::array<GradientStop, 4> stops;
    float opacity {};
};

struct Text {
    float fontHeight { labelMetricHeight };
    juce::Point<int> baseline;
    float rotationRadians {};
    juce::Colour ink;
};

struct Border {
    juce::Rectangle<int> bounds;
    float thickness {};
    juce::Point<float> translation;
    juce::Colour ink;
};

struct Feedback {
    bool visible {};
    juce::Rectangle<float> bounds;
    juce::Colour ink;
};

struct SecondPass {
    const Fill fill;
    const Text text;
    const Border border;
    const Feedback feedback;
};

struct Result {
    const Background first;
    const SecondPass second;
};

// Input dimensions are nonnegative; value/maximum must produce a finite position
// whose truncation fits int. These are the original defined arithmetic's bounds.
// Intentionally value / maximum, not a minimum-relative normalized proportion.
// This returns the original unclamped position, also consumed by MorphSlider.
bool hasDefinedPosition(const Input& input);
int sliderPosition(const Input& input);

// NoTextBox linear input travel in Cycle's V3 look-and-feel (inherited from V2).
// This inset does not apply to the custom paint bounds or morph-depth mapping.
int inputInset(int width, int height);

// Paint background, then any host-specific morph layer, then fill/text/border/feedback.
// Disabled state suppresses only background; the entire second pass remains visible.
// Gradient stop alpha and fill.opacity are separate operations, not premultiplied stops.
Background firstPass(const Input& input);
SecondPass secondPass(const Input& input);
Result calculate(const Input& input);

}
