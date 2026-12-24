#pragma once

#include "Midi/CanvasChromePalette.h"

namespace Daw::Palette {
using namespace Amaranth::CanvasChromePalette;

struct Scheme {
    const char* id;
    const char* name;
    std::array<juce::uint32, 6> stops;
    juce::Colour accent, selection, meterTop, meterBase;

    juce::Colour track(int index) const {
        static constexpr int order[] = { 4, 0, 5, 2, 3, 1 };
        return juce::Colour(stops[order[index % stops.size()]]);
    }

    juce::Image preview() const;
};

inline const Scheme schemes[] {
    { "burnt-alum", "Burnt Alum", { 0xff6a9ff3, 0xffddc294, 0xffc4a1d6, 0xffe38990, 0xffeb7553, 0xffe5a565 },
        juce::Colour(0xff8aaef0), juce::Colour(0xff395578), juce::Colour(0xffca6c70), juce::Colour(0xff82465e) },
    { "icy-hot", "Icy Hot", { 0xff6390ff, 0xff5ed9ed, 0xff9cd6f3, 0xffffbb80, 0xffff7950, 0xffed5354 },
        juce::Colour(0xff66c4f2), juce::Colour(0xff295779), juce::Colour(0xffff995b), juce::Colour(0xff397be6) },
    { "blues", "Blues", { 0xff8d85ed, 0xff658cf4, 0xff539ff5, 0xff64c7eb, 0xff5bd5cf, 0xffa9e3fb },
        juce::Colour(0xff6ad2ef), juce::Colour(0xff225976), juce::Colour(0xff65cbe4), juce::Colour(0xff475493) },
    { "bullion", "Bullion", { 0xffdd6950, 0xffde8454, 0xffeb9758, 0xfff7ae49, 0xfff9c55b, 0xffffdc98 },
        juce::Colour(0xfff3c97c), juce::Colour(0xff755031), juce::Colour(0xfff6c36d), juce::Colour(0xff9b5036) },
    { "greyscale", "Greyscale", { 0xff818181, 0xff999999, 0xffababab, 0xffb7b7b7, 0xffcdcdcd, 0xffe3e3e3 },
        juce::Colour(0xffcccaca), juce::Colour(0xff555555), juce::Colour(0xffcfcfcf), juce::Colour(0xff676767) }
};
inline const juce::Colour copper { 0xffe5a565 };
inline const juce::Colour note { 0xffdedbd5 };
inline const juce::Colour master { 0xffdad4c8 };
inline const juce::Colour masterSurface { 0xff282631 };
inline const juce::Colour divider { 0xff080b10 };
inline const juce::Colour rulerSurface { 0xff252b36 };
}
