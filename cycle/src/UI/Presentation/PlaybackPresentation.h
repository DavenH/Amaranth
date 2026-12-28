#pragma once

#include <cstdint>

#include <UI/Presentation/ViewportGeometry.h>

namespace PlaybackPresentation {

inline constexpr int controlWidth = 64;

struct Style {
    float backgroundBrightness { 0.1f };
    float bandBrightness { 0.4f };
    float bandOpacity { 0.5f };
    std::uint32_t endArgb { 0xff967832 };
    std::uint32_t headArgb { 0xffffffff };
};

inline constexpr Style style {};

enum class PointerAction { None, Position, Depth };

struct PointerEdit {
    PointerAction action { PointerAction::None };
    float value {};
    bool repaintMorph {};
};

struct Controls {
    juce::Rectangle<int> attack;
    juce::Rectangle<int> full;
};

struct Frame {
    juce::Rectangle<int> clip;
    juce::Rectangle<float> band;
    juce::Rectangle<int> bandClip;
    juce::Rectangle<float> endCap;
    juce::Rectangle<float> headCap;
    juce::Point<int> eye;
    int endLineX {};
    int headLineX {};
    int height {};
};

struct EnvelopeCursor {
    juce::Point<float> first;
    juce::Point<float> second;
    float lineWidth { 1.f };
    float brightness { 0.3f };
    float opacity { 1.f };
};

Controls controls(int width, int height);
float pointerPosition(int localX, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);
PointerEdit pointerEdit(bool left, bool right, bool middle, float position, float progress, float depth);
float zoomDepth(bool attack, float depth);
Frame frame(int width, int height, float progress, float depth, const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, juce::Point<int> eyeSize);
void paint(juce::Graphics& graphics, const Frame& frame, const juce::Image& eye);
EnvelopeCursor envelopeCursor(float position);
EnvelopeCursor projectEnvelopeCursor(const EnvelopeCursor& cursor, const ViewportGeometry::Bounds& bounds,
                                     const ZoomRect& zoom);

}
