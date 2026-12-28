#pragma once

#include <array>
#include <optional>

#include "JuceHeader.h"

namespace CubeDisplayPresentation {

inline constexpr int cornerCount = 8;
inline constexpr int faceCount = 6;

struct Corner {
    float time {};
    float red {};
    float blue {};
};

struct Input {
    int width {};
    int height {};
    float time {};
    float red {};
    float blue {};
    // Original lineVerts order: time bit 2, red bit 1, blue bit 0.
    // Absence is the defined no-selection sentinel, not a zero-filled selected cube.
    std::optional<std::array<Corner, cornerCount>> corners;
    int selectedCorner { -1 };
    bool linkTime {};
    bool linkRed {};
    bool linkBlue {};
    bool envelope {};
};

struct Face {
    std::array<juce::Point<float>, 4> points;
    juce::Point<float> centre;
    juce::Point<float> edge;
    juce::Colour inner;
    juce::Colour outer;
};

struct Axis {
    juce::Point<float> from;
    juce::Point<float> to;
    juce::Colour ink;
    float thickness { 3.f };
};

struct Marker {
    juce::Rectangle<float> outer;
    juce::Rectangle<float> inner;
    juce::Colour outerInk;
    juce::Colour innerInk;
};

using Background = std::array<Face, faceCount>;

struct Foreground {
    // Pass order: axes, cursor, selected faces, outer/inner corner pairs.
    std::array<Axis, 3> axes;
    juce::Rectangle<float> cursor;
    juce::Colour cursorInk;
    bool hasSelection {};
    std::array<Face, faceCount> faces;
    std::array<Marker, cornerCount> markers;
    int markerCount {};
};

Background background(int width, int height);
Foreground foreground(const Input& input);
std::array<bool, cornerCount> linkedCorners(int selectedCorner, bool linkTime, bool linkRed, bool linkBlue);

}
