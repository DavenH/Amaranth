#pragma once

#include <juce_graphics/juce_graphics.h>

namespace Amaranth {

struct PlotGrid {
    int columns, rows;
    int majorX, majorY;

    void draw(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour minor, juce::Colour major) const {
        for (int i = 0; i <= columns; ++i) {
            g.setColour(i % majorX == 0 ? major : minor);
            g.drawVerticalLine(juce::roundToInt(area.getX() + area.getWidth() * i / columns),
                    area.getY(), area.getBottom());
        }
        for (int i = 0; i <= rows; ++i) {
            g.setColour(i % majorY == 0 ? major : minor);
            g.drawHorizontalLine(juce::roundToInt(area.getY() + area.getHeight() * i / rows),
                    area.getX(), area.getRight());
        }
    }
};

}
