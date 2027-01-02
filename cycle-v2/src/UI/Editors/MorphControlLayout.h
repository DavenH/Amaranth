#pragma once

#include <JuceHeader.h>
#include <Curve/Mesh/MorphDimensions.h>

namespace CycleV2 {

class MorphControlLayout {
public:
    MorphControlLayout(juce::Rectangle<float> bounds, int count,
            MorphDimensions::Plane plane = MorphDimensions::Plane::RedBlue);
    juce::Rectangle<float> dimensionsButton() const;
    juce::Rectangle<float> shortcutAnchor() const;
    juce::Rectangle<float> diagram() const;
    juce::Rectangle<float> row(int axis) const;
    juce::Rectangle<float> rail(int axis) const;
    juce::Rectangle<float> axisButton(int axis) const;
    juce::Rectangle<float> link(int axis) const;
    juce::Rectangle<float> vertexRow(int slot) const;
    juce::Rectangle<float> vertexStep(int direction) const;
    static juce::Rectangle<float> vertexRail(juce::Rectangle<float> row);

    static constexpr float inspectorHeader = 36.f;
    static constexpr int propertyCount = 7;
    static float width(float contentWidth, int count);
    juce::Rectangle<float> vertices() const { return inspector; }
    juce::Rectangle<float> keyboardFocus(int axis) const;

    MorphDimensions dimensions;
    juce::Rectangle<float> morph;
    juce::Rectangle<float> inspector;

private:
    float stride {};
};

}
