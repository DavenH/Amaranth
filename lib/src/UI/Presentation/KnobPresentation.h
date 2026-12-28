#pragma once

#include "JuceHeader.h"

namespace KnobPresentation {

inline constexpr float labelMetricHeight = 7.4f;
// Preserve the original RotaryVerticalDrag default independently of painted knob size.
inline constexpr int dragSensitivity = 250;

juce::Colour defaultColour();

struct RadiusFactors {
    float inner { 0.6f };
    float band { 0.3f };
};

struct Input {
    int width {};
    int height {};
    double value { 0.5 };
    float gapAngle { 1.2f };
    RadiusFactors radii;
    juce::Colour colour { defaultColour() };
};

struct Geometry {
    juce::Point<float> centre;
    float size {};
    float outerRadius {};
    float innerRadius {};
    float startAngle {};
    float valueAngle {};
    float endAngle {};
    float lightStartAngle {};
    float dividerAngle {};
};

struct RadialGradient {
    juce::Colour inner;
    juce::Point<float> centre;
    juce::Colour outer;
    juce::Point<float> edge;
};

struct Glow {
    float radius {};
    juce::Colour colour;
};

struct Divider {
    juce::Line<float> line;
    juce::Path shape;
    juce::Colour ink { juce::Colours::black };
    float thickness { 1.f };
};

struct Text {
    const juce::Point<int> baseline;
    const juce::Colour ink;
    const float fontHeight { labelMetricHeight };
};

struct Result {
    const Geometry geometry;
    const juce::Path band;
    const juce::Path light;
    const RadialGradient darkGradient;
    const RadialGradient lightGradient;
    const Glow glow;
    const Divider divider;
};

// The initial factors above preserve setDefaults; this is the original resized update.
// A zero size intentionally retains the original floating-point division result.
RadiusFactors resizedFactors(int width, int height);

// The source owner supplies its normalized 0–1 value. Positive dimensions, finite
// factors and representable angles are required. The legacy formula itself remains
// direct: no reversal, clamping or slider-range mapping is introduced here.
bool hasDefinedGeometry(const Input& input);
Result calculate(const Input& input);
Text textForBounds(int width, int height, int textAdvance);

}
