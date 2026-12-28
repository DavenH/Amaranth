#include "PlaybackPresentation.h"

namespace PlaybackPresentation {

Controls controls(int width, int height) {
    juce::Rectangle<int> bounds(0, 0, width, height);
    auto buttons = bounds.removeFromLeft(controlWidth);
    buttons.reduce(2, 1);
    const auto attack = buttons.removeFromLeft(24);
    buttons.removeFromLeft(8);
    return { attack, buttons };
}

float pointerPosition(int localX, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    return juce::jlimit(0.f, 1.f, ViewportGeometry::invertX(localX - controlWidth, bounds, zoom));
}

PointerEdit pointerEdit(bool left, bool right, bool middle, float position, float progress, float depth) {
    if (left) {
        return { PointerAction::Position, position, false };
    }
    if (right) {
        return { PointerAction::Depth, juce::jmax(0.f, position - progress), true };
    }
    if (middle && depth != 0.f) {
        return { PointerAction::Depth, 0.f, false };
    }
    return {};
}

float zoomDepth(bool attack, float depth) {
    return attack ? juce::jlimit(0.001f, 1.f, depth * 0.2f) : 1.f;
}

Frame frame(int width, int height, float progress, float depth, const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, juce::Point<int> eyeSize) {
    const float minimum = ViewportGeometry::scaleX(juce::jmax(0.f, progress), bounds, zoom) + controlWidth;
    const float maximum = ViewportGeometry::scaleX(juce::jmin(1.f, progress + depth), bounds, zoom) + controlWidth;
    const float head = ViewportGeometry::scaleX(progress, bounds, zoom) + controlWidth;
    const float bandWidth = maximum - minimum;
    Frame result;
    result.clip = { controlWidth, 0, width - controlWidth, height };
    result.band = { minimum, 0.f, bandWidth, float(height) };
    result.bandClip = { int(minimum), 0, int(bandWidth), height };
    result.endCap = { maximum - 1.f, height - 2.f, 3.f, 3.f };
    result.headCap = { head - 1.f, -1.5f, 3.f, 3.f };
    result.eye = { int(head + (bandWidth - eyeSize.x) / 2.f), (height - eyeSize.y) / 2 };
    result.endLineX = int(maximum);
    result.headLineX = int(head);
    result.height = height;
    return result;
}

void paint(juce::Graphics& graphics, const Frame& frame, const juce::Image& eye) {
    graphics.fillAll(juce::Colour::greyLevel(style.backgroundBrightness));
    juce::Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(frame.clip);
    graphics.setColour(juce::Colour(style.endArgb));
    graphics.drawVerticalLine(frame.endLineX, 0.f, float(frame.height));
    graphics.fillEllipse(frame.endCap);
    graphics.setColour(juce::Colour(style.headArgb));
    graphics.drawVerticalLine(frame.headLineX, 0.f, float(frame.height));
    graphics.fillEllipse(frame.headCap);
    graphics.setColour(juce::Colour::greyLevel(style.bandBrightness));
    graphics.setOpacity(style.bandOpacity);
    graphics.fillRect(frame.band);
    graphics.reduceClipRegion(frame.bandClip);
    graphics.drawImageAt(eye, frame.eye.x, frame.eye.y);
}

EnvelopeCursor envelopeCursor(float position) {
    return { { position, 0.f }, { position, 1.f } };
}

EnvelopeCursor projectEnvelopeCursor(const EnvelopeCursor& cursor, const ViewportGeometry::Bounds& bounds,
                                     const ZoomRect& zoom) {
    auto projected = cursor;
    projected.first = { ViewportGeometry::scaleX(cursor.first.x, bounds, zoom),
                        ViewportGeometry::scaleY(cursor.first.y, bounds, zoom) };
    projected.second = { ViewportGeometry::scaleX(cursor.second.x, bounds, zoom),
                         ViewportGeometry::scaleY(cursor.second.y, bounds, zoom) };
    return projected;
}

}
