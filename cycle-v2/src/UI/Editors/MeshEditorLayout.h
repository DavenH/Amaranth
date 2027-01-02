#pragma once

#include "JuceHeader.h"

namespace CycleV2 {

struct EmbeddedEditorHeaderLayout;
class MeshEditorLayout {
public:
    MeshEditorLayout(juce::Rectangle<float> content, int dimensionCount);

    juce::Rectangle<float> controls() const;
    juce::Rectangle<float> surface() const;
    juce::Rectangle<float> curve() const;
    static constexpr float headerHeight = 46.f;
    static EmbeddedEditorHeaderLayout headerLayout(juce::Rectangle<float> panel);
    static juce::Rectangle<float> contentBounds(juce::Rectangle<float> panel);
    static juce::Rectangle<float> staticEditorBounds(juce::Rectangle<float> fullBounds);

private:
    juce::Rectangle<float> content;
    int dimensionCount;
};

}
