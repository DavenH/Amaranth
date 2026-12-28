#pragma once

#include <JuceHeader.h>

namespace Amaranth::Properties {

struct DialColours {
    juce::Colour border, accent, tick, face, rim, pointer;
};

// The marker follows the parameter mapping, including skew and custom ranges.
inline void paintRotaryDial(juce::Graphics& g, juce::Slider& slider, double reference, DialColours colours) {
    using namespace juce;
    const auto bounds = slider.getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float radius = 0.5f * jmin(bounds.getWidth(), bounds.getHeight()) - 4.f;
    const float limit = MathConstants<float>::pi * 0.78f;
    auto angle = [&](double value) { return limit * (2.f * (float) slider.valueToProportionOfLength(value) - 1.f); };
    const float position = angle(slider.getValue());
    auto arc = [&](float a, float b, Colour colour) {
        Path path;
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.f, a, b, true);
        g.setColour(colour);
        g.strokePath(path, PathStrokeType(3.f, PathStrokeType::curved, PathStrokeType::rounded));
    };
    arc(-limit, limit, colours.border);
    arc(-limit, position, colours.accent);
    g.setColour(colours.tick);
    g.drawLine({ centre.getPointOnCircumference(radius - 2.f, angle(reference)),
            centre.getPointOnCircumference(radius + 3.f, angle(reference)) }, 1.5f);
    const auto dial = bounds.withSizeKeepingCentre(2 * radius - 8, 2 * radius - 8);
    g.setColour(colours.face);
    g.fillEllipse(dial);
    g.setColour(slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(true) ? colours.accent : colours.rim);
    g.drawEllipse(dial, 1.f);
    g.setColour(colours.pointer);
    g.drawLine({ centre.getPointOnCircumference(4.f, position),
            centre.getPointOnCircumference(radius - 6.f, position) }, 2.5f);
}

}
