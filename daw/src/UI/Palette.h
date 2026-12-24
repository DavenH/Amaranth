#pragma once

#include "Midi/CanvasChromePalette.h"
#include "UI/WaveformGradients.h"

namespace Daw::Palette {
using namespace Amaranth::CanvasChromePalette;

struct Scheme {
    explicit Scheme(const Amaranth::WaveformGradients::Entry& entry);
    juce::Colour track(int index) const {
        static constexpr int order[] = { 4, 1, 5, 2, 0, 3 };
        return stops[order[index % stops.size()]];
    }

    const char* id;
    const char* name;
    juce::Image gradient;
    std::array<juce::Colour, 6> stops;
    juce::Colour accent, selection, meterTop, meterBase;
};

const std::vector<Scheme>& schemes();

inline const juce::Colour copper { 0xffe5a565 };
inline const juce::Colour note { 0xffdedbd5 };
inline const juce::Colour master { 0xffdad4c8 };
inline const juce::Colour masterSurface { 0xff282631 };
inline const juce::Colour divider { 0xff080b10 };
inline const juce::Colour rulerSurface { 0xff252b36 };
}
