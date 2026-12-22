#pragma once

#include "Midi/CanvasChromePalette.h"

namespace Daw::Palette {
using namespace Amaranth::CanvasChromePalette;

// Burnt Alum samples at 120, 192, 240, 312 and 384, lifted for dark surfaces.
inline const juce::Colour tracks[] {
    juce::Colour(0xffe5a565), juce::Colour(0xff97aee2), juce::Colour(0xffc4a1d6),
    juce::Colour(0xffddc294), juce::Colour(0xffe38990)
};
inline const juce::Colour focus { 0xffe5ae6b };
inline const juce::Colour areaSelection { 0xff813e06 };
inline const juce::Colour master { 0xffdad4c8 };
inline const juce::Colour masterSurface { 0xff2a2726 };
inline const juce::Colour divider { 0xff080b10 };
inline const juce::Colour rulerSurface { 0xff252b36 };
}
