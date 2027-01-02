#pragma once

#include <JuceHeader.h>

namespace Amaranth::Properties {

struct DialColours {
    juce::Colour border, accent, tick, face, rim, pointer;
};

inline void paintRotaryDial(juce::Graphics& g, juce::Rectangle<float> bounds, float value,
        float reference, DialColours colours, bool highlighted = false, float scale = 1.f,
        float pointerInsetRatio = 0.f) {
    using namespace juce;
    const auto centre = bounds.getCentre();
    const float radius = 0.5f * jmin(bounds.getWidth(), bounds.getHeight()) - 4.f * scale;
    if (radius <= 8.f * scale) {
        return;
    }
    const float limit = MathConstants<float>::pi * 0.78f;
    auto angle = [&](float unit) { return limit * (2.f * unit - 1.f); };
    const float position = angle(value);
    auto arc = [&](float a, float b, Colour colour) {
        Path path;
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.f, a, b, true);
        g.setColour(colour);
        g.strokePath(path, PathStrokeType(3.f * scale, PathStrokeType::curved, PathStrokeType::rounded));
    };
    arc(-limit, limit, colours.border);
    arc(-limit, position, colours.accent);
    g.setColour(colours.tick);
    g.drawLine({ centre.getPointOnCircumference(radius - 2.f * scale, angle(reference)),
            centre.getPointOnCircumference(radius + 3.f * scale, angle(reference)) }, 1.5f * scale);
    const auto dial = bounds.withSizeKeepingCentre(2 * radius - 8.f * scale, 2 * radius - 8.f * scale);
    g.setColour(colours.face);
    g.fillEllipse(dial);
    g.setColour(highlighted ? colours.accent : colours.rim);
    g.drawEllipse(dial, scale);
    g.setColour(colours.pointer);
    if (pointerInsetRatio > 0.f) {
        const float tip = radius - 6.f * scale;
        const float start = jmax(4.f * scale, tip * pointerInsetRatio);
        g.drawLine({ centre.getPointOnCircumference(start, position),
                centre.getPointOnCircumference(tip, position) }, 2.5f * scale);
    } else {
        g.drawLine({ centre.getPointOnCircumference(radius - 3.f * scale, position),
                centre.getPointOnCircumference(radius + 3.f * scale, position) }, 2.f * scale);
    }
}

// The marker follows the parameter mapping, including skew and custom ranges.
inline void paintRotaryDial(juce::Graphics& g, juce::Slider& slider, double reference, DialColours colours,
        float pointerInsetRatio = 0.f) {
    paintRotaryDial(g, slider.getLocalBounds().toFloat(),
            (float) slider.valueToProportionOfLength(slider.getValue()),
            (float) slider.valueToProportionOfLength(reference), colours,
            slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(true), 1.f, pointerInsetRatio);
}

}
