#pragma once

#include <vector>

#include "InsetLabelPresentation.h"

namespace TabbedSelectorPresentation {

inline constexpr int radius = 5;
inline constexpr int verticalSpace = 5;
inline constexpr float measurementFontHeight = 14.f;

struct Geometry {
    int width {};
    int height {};
    int tabCount {};
    int tabHeight { 1 };
};

struct Shape {
    juce::Path path;
    juce::Path outlinePath;
    juce::Colour fill;
    juce::Colour outline;
    bool selected {};
};

struct Label {
    juce::String text;
    juce::Rectangle<int> bounds;
    InsetLabelPresentation::Style style;
    int startY {};
};

struct Frame {
    Geometry geometry;
    juce::Colour background { juce::Colours::black };
    std::vector<Shape> shapes;
    std::vector<Label> labels;
};

Geometry geometry(int width, int height, int tabCount);
juce::Rectangle<int> tabBounds(const Geometry& geometry, int index);
int hitTest(const Geometry& geometry, juce::Point<int> position);
Frame frame(const Geometry& geometry, const juce::StringArray& names, int selectedTab, int hoveredTab);
juce::AffineTransform textTransform(const Geometry& geometry, const Label& label, int measuredNameWidth);
// Same original rotation/translation without the source font's compression.
juce::AffineTransform unscaledTextTransform(const Geometry& geometry, const Label& label);
void paint(juce::Graphics& graphics, const Frame& frame);

}
