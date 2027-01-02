#pragma once

#include "UI/Editors/MorphControlLayout.h"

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

class TrimeshLayout : public MorphControlLayout {
public:
    TrimeshLayout(juce::Rectangle<float> content, int dimensions);
    static juce::Rectangle<float> contentBounds(juce::Rectangle<float> panel);
    static juce::Rectangle<float> outputBounds(juce::Rectangle<float> content);
    static juce::String vertexParameterId(int slot);
    std::vector<TrimeshExpandedHitRegion> targets(const juce::String& outputParameter) const;

    juce::Rectangle<float> output;
    juce::Rectangle<float> surface;
    juce::Rectangle<float> ruler;
    juce::Rectangle<float> curve;

private:
    int count;
};

}
