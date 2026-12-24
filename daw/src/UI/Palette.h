#pragma once

#include "Midi/CanvasChromePalette.h"

namespace Daw::Palette {
using namespace Amaranth::CanvasChromePalette;

// Burnt Alum, lifting the dark red-violet band (208–240) for small controls and clips.
inline const juce::Colour berry { 0xffd48ba8 };
inline const juce::Colour periwinkle { 0xff97aee2 };
inline const juce::Colour copper { 0xffe5a565 };
inline const juce::Colour tracks[] {
    berry, periwinkle, copper, juce::Colour(0xffc4a1d6), juce::Colour(0xffe38990),
    juce::Colour(0xffddc294)
};
inline const juce::Colour focus { 0xffe890b9 };
inline const juce::Colour areaSelection { 0xff84344f };
inline const juce::Colour note { 0xffdedbd5 };
inline const juce::Colour meterRose { 0xffca6c70 };
inline const juce::Colour meterPlum { 0xff82465e };
inline const juce::Colour master { 0xffdad4c8 };
inline const juce::Colour masterSurface { 0xff2c232b };
inline const juce::Colour divider { 0xff080b10 };
inline const juce::Colour rulerSurface { 0xff252b36 };
}
