#pragma once

#include <array>
#include <JuceHeader.h>

namespace Amaranth {

enum class VectorKeyPalette { SmokedSilver, Silver, Ivory };

struct VectorKeyState {
    bool pressed = false;
    bool hovered = false;
    bool reference = false;
    bool inRange = false;
};

class VectorKeyPainter {
public:
    static constexpr float accidentalWidth = 0.66f;
    static constexpr float accidentalLength(VectorKeyPalette palette) {
        return palette == VectorKeyPalette::Ivory ? 0.622f : 0.675f;
    }

    using Cutouts = std::array<juce::Rectangle<float>, 2>;

    static juce::Range<float> stripPosition(int note, float keyWidth);

    template <typename BoundsForNote>
    static Cutouts cutoutsFor(int note, int first, int last, BoundsForNote bounds) {
        Cutouts result;
        if (!juce::MidiMessage::isMidiNoteBlack(note)) {
            if (note > first && juce::MidiMessage::isMidiNoteBlack(note - 1)) {
                result.front() = bounds(note - 1);
            }
            if (note < last && juce::MidiMessage::isMidiNoteBlack(note + 1)) {
                result.back() = bounds(note + 1);
            }
        }
        return result;
    }

    void paintStripKey(juce::Graphics&, const juce::KeyboardComponentBase&, juce::Rectangle<float>,
            VectorKeyPalette, int note, VectorKeyState, int middleC = 3) const;
    void paint(juce::Graphics&, juce::Rectangle<float>, VectorKeyPalette, int note,
            VectorKeyState, int middleC = 3, bool vertical = false, Cutouts cutouts = {}) const;

private:
    mutable juce::Image naturalBloom, accidentalBloom, grain;
};

}
