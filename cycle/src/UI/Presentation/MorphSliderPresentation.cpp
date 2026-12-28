#include <cmath>

#include "MorphSliderPresentation.h"

namespace MorphSliderPresentation {

Overlay overlay(const HSliderPresentation::Input& slider, float depth, juce::Point<int> eyeSize) {
    const int maxSize = slider.horizontal ? slider.width : slider.height;
    const int start = juce::jlimit(0, maxSize, HSliderPresentation::sliderPosition(slider) + 2);
    const int end = slider.horizontal ? int(slider.width * (slider.value + depth)) :
                                       int(slider.height * (1 - slider.value - depth));
    const int pos = juce::jlimit(0, maxSize, end);
    const int eyePos = pos + (start - pos) / 2;

    Overlay result;
    result.bounds = slider.horizontal ? juce::Rectangle<int>(start, 0, pos - start, slider.height) :
                                        juce::Rectangle<int>(0, pos, slider.width, start - pos);
    result.eyePosition = slider.horizontal ? juce::Point<int>(eyePos - eyeSize.x / 2, (slider.height - eyeSize.y) / 2) :
                                            juce::Point<int>((slider.width - eyeSize.x) / 2, eyePos - eyeSize.y / 2);
    result.ink = juce::Colour::greyLevel(0.4f).withAlpha(0.4f);
    return result;
}

float depthFromPointer(float x, float width, double value) {
    x /= width;
    const float diff = juce::jmax(0.f, x) - value;
    return std::fabs(diff);
}

}
