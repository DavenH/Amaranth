#pragma once

#include <Util/Util.h>

#include "JuceHeader.h"

namespace TabbedSelectorReference {

// Frozen active TabbedSelector/InsetLabel recipe, never derived from the new presenters.
inline juce::Path path(int width, int height, int count, int tabHeight, int index, bool selected) {
    const float halfPi = juce::MathConstants<float>::halfPi;
    const float rad = 5;
    const float startY = float(5 + index * tabHeight);
    const float endY = startY + float(tabHeight) - 2;
    const float endX = float(width - 2);
    juce::Path result;
    result.startNewSubPath(0, startY);
    if (selected && index > 0) {
        result.addCentredArc(rad, startY - 2.f * rad, rad, 2 * rad, 0, 3.f * halfPi, 2 * halfPi, false);
    }
    result.lineTo(endX - rad, startY);
    result.addCentredArc(endX - rad - 1, startY + rad, rad, rad, 0, 0, halfPi, false);
    result.lineTo(endX - 1, endY - rad);
    result.addCentredArc(endX - rad - 1, endY - rad, rad, rad, 0, halfPi, 2 * halfPi, false);
    result.lineTo(selected ? rad : 0, endY);
    if (selected && index < count - 1) {
        result.addCentredArc(rad, endY + 2 * rad, rad, 2 * rad, 0, 4 * halfPi, 3 * halfPi, false);
    } else if (selected) {
        result.lineTo(0, endY);
    }
    if (selected) {
        result.lineTo(0, float(height));
    }
    result.closeSubPath();
    return result;
}

inline void background(juce::Graphics& graphics, int width, int height, int count, int selected, int hovered) {
    graphics.fillAll(juce::Colours::black);
    const int tabHeight = count == 0 ? 1 : int(float(height - 10) / float(count) - 0.5f);
    for (int index = 0; index < count; ++index) {
        if (index != selected) {
            graphics.setColour(juce::Colour::greyLevel(index == hovered ? 0.20f : 0.15f));
            graphics.fillPath(path(width, height, count, tabHeight, index, false));
        }
    }
    if (selected >= 0) {
        const auto selectedPath = path(width, height, count, tabHeight, selected, true);
        graphics.setColour(juce::Colour(0.60f, 0.35f, 0.25f, 1.f));
        graphics.fillPath(selectedPath);
        graphics.setColour(juce::Colour(0.60f, 0.35f, 0.40f, 1.f));
        graphics.strokePath(selectedPath, juce::PathStrokeType(1.f), juce::AffineTransform::translation(-0.5f, -0.5f));
    }
}

inline void paint(juce::Graphics& graphics, int width, int height, const juce::StringArray& names,
                  int selected, int hovered) {
    const int tabHeight = names.isEmpty() ? 1 : int(float(height - 10) / float(names.size()) - 0.5f);
    background(graphics, width, height, names.size(), selected, hovered);
    const juce::Font measure(juce::FontOptions(14, juce::Font::bold));
    for (int index = 0; index < names.size(); ++index) {
        const auto name = names[index].toUpperCase();
        const int length = juce::roundToInt(Util::getStringWidth(measure, name));
        const float scale = float(juce::jmin(tabHeight - 20, length)) / float(length);
        auto transform = juce::AffineTransform().rotated(juce::MathConstants<float>::halfPi);
        transform = transform.scaled(1.f, scale).translated(4, float(5 + index * tabHeight));
        juce::Image label(juce::Image::ARGB, tabHeight, width, true);
        juce::Graphics temporary(label);
        const juce::Rectangle<int> bounds(0, 0, tabHeight, width);
        temporary.setFont(juce::Font(juce::FontOptions(15, juce::Font::bold)));
        temporary.setColour(juce::Colour::fromHSV(0.6f, index == selected ? 0.45f : 0.f,
                0.3f + (index == selected ? 0.28f : index == hovered ? 0.18f : 0.f), 1.f));
        temporary.drawText(name, bounds, juce::Justification::centred, false);
        temporary.addTransform(juce::AffineTransform::translation(-0.8f, 0.8f));
        temporary.setColour(juce::Colours::black);
        temporary.drawText(name, bounds, juce::Justification::centred, false);
        graphics.drawImageTransformed(label, transform.translated(float(width - 6), 0));
    }
}

}
