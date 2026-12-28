#include "TickBoxPresentation.h"

namespace TickBoxPresentation {

Frame frame(juce::Rectangle<float> bounds) {
    const int size = 2 * int(bounds.getWidth() * 0.5f) - 5;
    const juce::Rectangle<int> rectangle(int(bounds.getX() - 1), int(bounds.getY()), size, size);
    Frame result;
    result.outline = rectangle.toFloat().translated(-0.5f, 2.5f);
    result.fill = result.outline.getSmallestIntegerContainer().reduced(2, 2);
    return result;
}

}
