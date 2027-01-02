#pragma once

#include "Nodes/Trimesh/Model/TrimeshNodeModel.h"

#include <JuceHeader.h>
#include <Curve/Mesh/MorphDimensions.h>

#include <array>
#include <vector>

namespace CycleV2 {

class MorphControlLayout;

class TrimeshSidePanelRenderer {
public:
    struct AxisState {
        juce::String label;
        juce::String shortLabel;
        juce::Colour colour;
        float value {};
        bool primary {};
        bool linked {};
    };

    static void drawRuler(juce::Graphics& g, juce::Rectangle<float> bounds, float x, juce::Colour colour);
    static void drawSidePanel(
            juce::Graphics& g,
            const MorphControlLayout& layout,
            const std::array<AxisState, 3>& axes,
            const std::vector<TrimeshCubePreviewVertex>& cubeVertices,
            const std::vector<TrimeshVertexParameter>& parameters,
            const std::array<juce::String, 6>& guideAttachmentLabels,
            const juce::String& feedbackParameter,
            int selected, int interceptCount);
    static void drawMorphCubePreview(
            juce::Graphics& g,
            juce::Rectangle<float> area,
            const std::array<AxisState, 3>& axes,
            const std::vector<TrimeshCubePreviewVertex>& cubeVertices);
    static void drawReducedMorphPreview(
            juce::Graphics& graphics, juce::Rectangle<float> area,
            const std::array<AxisState, 3>& axes, MorphDimensions dimensions,
            const std::vector<TrimeshCubePreviewVertex>& vertices);
    static int vertexParameterSlot(const juce::String& id, int slotCount);
    static juce::Rectangle<float> morphMarkerBounds(
            juce::Rectangle<float> rail,
            float value);
    static juce::Rectangle<float> morphColumnHeaderBounds(
            juce::Rectangle<float> button,
            juce::Rectangle<float> firstRow);
    static juce::String propertyTooltip(const std::vector<TrimeshVertexParameter>& parameters,
            const juce::String& id);
    static bool showsGuideControlsForParameter(const juce::String& parameterId);
    static juce::Rectangle<float> vertexParameterGuideGainBounds(
            juce::Rectangle<float> parameterRow);
    static juce::Rectangle<float> vertexParameterGuideBounds(juce::Rectangle<float> parameterRow);

private:

    static void drawVertexParameter(
            juce::Graphics& graphics, juce::Rectangle<float> row,
            const TrimeshVertexParameter& parameter,
            const std::array<juce::String, 6>& guideAttachmentLabels,
            const juce::String& feedbackParameter);
};

}
