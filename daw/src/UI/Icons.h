#pragma once

#include <JuceHeader.h>

namespace Daw {

struct Theme;

enum class FaderAxis { Horizontal, Vertical };

void paintFaderThumb(juce::Graphics&, juce::Point<float> centre, FaderAxis axis,
        const Theme&, juce::Colour fill);

enum class SignalMode { Off, Waveform, Spectrum };

void paintRotary(juce::Graphics&, juce::Point<float> centre, float radius, float position,
        juce::Slider::RotaryParameters arc, juce::Colour outline, juce::Colour accent,
        juce::Colour ink, juce::Colour background, bool active);

enum class Icon {
    Undo, Redo, Home, Play, Pause, Stop, Loop, ZoomOut, ZoomIn,
    Expand, Restore, Velocity, Controllers, Mixer, Compact, Snap, Clear, Record, XY, Simplify, Steps, Connections, Power, Count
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
