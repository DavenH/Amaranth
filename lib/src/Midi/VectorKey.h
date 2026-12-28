#pragma once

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

    void paint(juce::Graphics&, juce::Rectangle<float>, VectorKeyPalette, int note,
            VectorKeyState, int middleC = 3, bool vertical = false) const;

private:
    mutable juce::Image naturalBloom, accidentalBloom, grain;
};

}
