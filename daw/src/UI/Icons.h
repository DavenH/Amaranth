#pragma once

#include <JuceHeader.h>

#include "UI/Palette.h"

namespace Daw {

void paintClipLink(juce::Graphics&, juce::Point<float> centre);
void paintComparisonMark(juce::Graphics&, const Theme&, juce::Point<int> centre, int view, int width);

enum class FaderAxis { Horizontal, Vertical };

void paintFaderThumb(juce::Graphics&, juce::Point<float> centre, FaderAxis axis,
        const Theme&, juce::Colour fill);

enum class SignalMode { Off, Waveform, Spectrum };

void paintRotary(juce::Graphics&, juce::Point<float> centre, float radius, float position,
        juce::Slider::RotaryParameters arc, juce::Colour outline, juce::Colour accent,
        juce::Colour ink, juce::Colour background, bool active);

enum class Icon {
    Undo, Redo, History, Home, Play, Pause, Stop, Loop, ZoomOut, ZoomIn,
    Expand, Restore, Velocity, Controllers, Mixer, Compact, Snap, Clear, Record, XY, Simplify, Steps,
    Earlier, Later, Close, Headphones, Connections, Power, Knob, Keys, Slider, Edit, MoveClip, Branch, RestorePoint, Mute, Solo, MoreActions, Count
};

void paintIcon(juce::Graphics&, Icon, juce::Point<float> centre, float size);

class IconButton final : public juce::TextButton {
public:
    explicit IconButton(Icon icon);
    void show(Icon icon);
    void paintButton(juce::Graphics&, bool over, bool down) override;

private:
    Icon symbol = Icon::Count;
};

}
