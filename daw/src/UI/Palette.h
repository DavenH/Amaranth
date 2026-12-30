#pragma once

#include "Midi/PresetMidiEditor.h"

namespace Daw {

struct Theme : Amaranth::MidiEditorPalette {
    explicit Theme(bool light = false);

    static juce::Font boldFont(float height);
    juce::Colour inkOn(juce::Colour fill) const;

    bool mesa;
    juce::Colour surface;
    juce::Colour insetBackground;
    juce::Colour rulerSurface;
    juce::Colour border;
    juce::Colour strongBorder;
    juce::Colour selectionOutline;
    juce::Colour areaSelection;
    juce::Colour divider;
    juce::Colour destructive;
    juce::Colour copper;
    juce::Colour periwinkle;
    juce::Colour meterRose;
    juce::Colour meterPlum;
    juce::Colour master;
    std::array<juce::Colour, 6> tracks;
};

inline const Theme fold;

}
