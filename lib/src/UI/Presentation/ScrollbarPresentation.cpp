#include "ScrollbarPresentation.h"

namespace ScrollbarPresentation {

Frame frame(juce::Rectangle<int> bounds, bool vertical, int thumbStart, int thumbSize) {
    Frame result;
    result.slot = bounds.toFloat();
    result.slotColour = juce::Colour::greyLevel(0.09f);
    result.thumbColour = juce::Colour::greyLevel(0.23f);
    result.outlineColour = juce::Colours::black;

    if (thumbSize > 0) {
        const float adjustment = bounds.getWidth() > 8 && bounds.getWidth() < bounds.getHeight() ? 1.f : 0.f;
        // thumbStart is already in the drawing coordinate system, not relative to bounds.
        if (vertical) {
            result.thumb = { float(bounds.getX()) + 0.5f, float(thumbStart) - 0.5f,
                             float(bounds.getWidth()) - adjustment, float(thumbSize) - adjustment + 1.f };
        } else {
            result.thumb = { float(thumbStart) - 0.5f, float(bounds.getY()) + 0.5f,
                             float(thumbSize) - adjustment + 1.f, float(bounds.getHeight()) - adjustment };
        }
    }

    return result;
}

void draw(juce::Graphics& graphics, const Frame& frame) {
    graphics.fillAll(juce::Colours::black);
    juce::Path slotPath;
    slotPath.addRectangle(frame.slot);
    juce::Path thumbPath;
    if (!frame.thumb.isEmpty()) {
        thumbPath.addRectangle(frame.thumb);
    }

    graphics.setColour(frame.slotColour);
    graphics.fillPath(slotPath);
    graphics.setColour(frame.thumbColour);
    graphics.fillPath(thumbPath);
    graphics.setColour(frame.outlineColour);
    graphics.strokePath(thumbPath, juce::PathStrokeType(1.f));
}

}
