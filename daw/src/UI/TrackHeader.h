#pragma once

#include "Project/Project.h"
#include "UI/Icons.h"

namespace Daw {

struct TrackHeader {
    using Box = juce::Rectangle<int>;

    static constexpr int meterHeight = 2;
    explicit TrackHeader(Box row);
    void paint(juce::Graphics&, Tree track, const Theme&, juce::Colour tint, SignalMode,
            Box hovered, bool missing) const;
    Box hover(juce::Point<int>, Tree track, SignalMode next, juce::String& hint, juce::MouseCursor&) const;
    static void paintGainDial(juce::Graphics&, juce::Point<float> centre, float radius,
            const Theme&, juce::Colour tint, double gain, bool active);
    static juce::Font font(float height, bool bold = false);
    static SignalMode nextSignal(SignalMode, bool reverse);

    Box instrument(Tree track) const;
    Box meter, mute, solo, title, automate, signal, effects, gain;

private:
    void paintButtons(juce::Graphics&, Tree track, const Theme&, juce::Colour tint, Box hovered) const;
};

}
