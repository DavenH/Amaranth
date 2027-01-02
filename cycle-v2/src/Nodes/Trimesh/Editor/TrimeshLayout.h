#pragma once

#include <JuceHeader.h>

namespace CycleV2 {

enum class TrimeshExpandedHitRegionKind {
    MorphControl,
    MorphSpace,
    Playhead,
    OutputScale,
    PrimaryAxis,
    LinkToggle,
    VertexStep,
    VertexParameter,
    VertexGuideGain,
    VertexGuideAttachment
};

struct TrimeshExpandedHitRegion {
    TrimeshExpandedHitRegionKind kind;
    juce::Rectangle<float> bounds;
    juce::String parameterId;
    juce::String axisValue;
};

class TrimeshLayout {
public:
    TrimeshLayout(juce::Rectangle<float> content, int dimensions);
    static juce::Rectangle<float> contentBounds(juce::Rectangle<float> panel);
    static juce::Rectangle<float> outputBounds(juce::Rectangle<float> content);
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
    static juce::String vertexParameterId(int slot);
    std::vector<TrimeshExpandedHitRegion> targets(const juce::String& outputParameter) const;

    static constexpr float headerHeight = 46.f;
    static constexpr float inspectorHeader = 36.f;
    static constexpr int propertyCount = 7;

    juce::Rectangle<float> output;
    juce::Rectangle<float> surface;
    juce::Rectangle<float> ruler;
    juce::Rectangle<float> curve;
    juce::Rectangle<float> morph;
    juce::Rectangle<float> inspector;

private:
    int count;
    float stride {};
};

}
