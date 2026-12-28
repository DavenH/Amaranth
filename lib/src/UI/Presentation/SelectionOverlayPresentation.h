#pragma once

#include <array>
#include <memory>
#include <optional>

#include "../IConsole.h"
#include "PointOverlayPresentation.h"
#include "ViewportPresentation.h"

namespace SelectionOverlayPresentation {

struct PixelCorners {
    std::array<Vertex2, 4> points;
    ViewportGeometry::Bounds bounds { 0, 0 };
    ZoomRect zoom;
};

struct State {
    std::shared_ptr<const PointOverlayPresentation::Points> selectedWorld;
    std::optional<juce::Rectangle<float>> marquee;
    std::optional<PixelCorners> transformedCorners;
    int highlightedEdge { -1 };
    bool mouseOver {};

    bool sameGeometry(const State& other) const;
    bool operator==(const State& other) const;
};

struct Box {
    ViewportPresentation::Fill fill;
    Color outline;
    float lineWidth {};
};

struct Grip {
    juce::Rectangle<float> bounds;
    Color colour;
};

struct FinalSelection {
    Box box;
    std::optional<ViewportPresentation::Line> highlightedEdge;
    float highlightWidth { 1.f };
    Grip grip;
};

struct Frame {
    std::optional<FinalSelection> finalSelection;
    std::optional<Box> marquee;
};

struct InteriorFeedback {
    juce::String text;
    int priority {};
    juce::String keys;
    MouseUsage usage;
};

InteriorFeedback interiorFeedback();

// Original texture bake supplies its actual image dimensions; positioning keeps
// the original centre-minus-twelve offset independently of those dimensions.
juce::Point<float> gripPosition(const Vertex2* corners, std::size_t count);
std::optional<FinalSelection> finalSelection(const Vertex2* corners, std::size_t count,
        int highlightedEdge, const juce::Rectangle<float>& gripBounds);
Box marquee(const juce::Rectangle<float>& bounds);
std::optional<std::array<Vertex2, 4>> projectCorners(
        const State& state, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);
Frame frame(const State& state, const std::optional<std::array<Vertex2, 4>>& corners, juce::Point<float> gripSize);
Frame project(const State& state, const ViewportGeometry::Bounds& bounds,
              const ZoomRect& zoom, juce::Point<float> gripSize);

}
