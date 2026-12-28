#pragma once

#include <JuceHeader.h>

namespace Daw {

struct Theme;

enum class FaderAxis { Horizontal, Vertical };

void paintFaderThumb(juce::Graphics&, juce::Point<float> centre, FaderAxis axis,
        const Theme&, juce::Colour fill);

enum class SignalMode { Off, Waveform, Spectrum };

struct SignalSelector {
    SignalSelector(juce::Rectangle<int> header, bool master);
    static constexpr int width = 72;
    juce::Rectangle<int> bounds;

    SignalMode at(juce::Point<int> point) const;
    juce::Rectangle<int> segment(SignalMode mode) const;
    juce::Rectangle<int> hover(juce::Point<int> point, juce::String& hint) const;
    void paint(juce::Graphics&, const Theme&, SignalMode active, juce::Rectangle<int> hovered, juce::Colour tint) const;
};

enum class Icon {
    Undo, Redo, Home, Play, Pause, Stop, Loop, ZoomOut, ZoomIn,
    Expand, Restore, Velocity, Controllers, Mixer, Compact, Snap, Clear, Record, XY, Simplify, Steps, Count
};

class IconButton final : public juce::TextButton {
public:
    explicit IconButton(Icon icon);
    void show(Icon icon);
    void paintButton(juce::Graphics&, bool over, bool down) override;

private:
    Icon symbol = Icon::Count;
};

}
