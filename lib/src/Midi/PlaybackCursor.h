#pragma once

#include <JuceHeader.h>

namespace Amaranth::PlaybackCursor {

inline juce::Rectangle<int> bounds(float centre, int height) {
    return { juce::roundToInt(centre) - 6, 0, 13, height };
}

inline void paint(juce::Graphics& g, float centre, float top, float bottom, float tabHeight) {
    if (tabHeight > 0.f) {
        const float shoulder = top + tabHeight - 4.f;
        juce::Path tab;
        tab.startNewSubPath(centre - 4.5f, top);
        tab.lineTo(centre + 4.5f, top);
        tab.lineTo(centre + 4.5f, shoulder);
        tab.lineTo(centre, top + tabHeight);
        tab.lineTo(centre - 4.5f, shoulder);
        tab.closeSubPath();
        g.fillPath(tab);
    }
    const float start = top + tabHeight;
    g.fillRect(centre - 0.5f, start, 1.f, bottom - start);
}

}
