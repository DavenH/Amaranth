#pragma once

#include <JuceHeader.h>

#include "UI/Palette.h"
#include "UI/ToolbarIcons.h"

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

using Amaranth::Toolbar::Icon;
using Amaranth::Toolbar::IconButton;
using Amaranth::Toolbar::paintIcon;

}
