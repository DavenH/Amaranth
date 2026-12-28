#pragma once

#include <array>

#include <Curve/GuideCurveMesh.h>
#include <UI/Presentation/PanelControlsPresentation.h>
#include <Util/StringFunction.h>

#include "CurveViewportPresentation.h"

namespace GuideCurvePresentation {

struct Slider {
    juce::String name;
    juce::String hint;
    juce::Colour colour;
    double minimum {};
    double maximum { 1.0 };
    double interval { 0.025 };
    double initialValue {};
    StringFunction value;
    StringFunction console;
};

struct Controls {
    PanelControlsPresentation::Frame frame;
    juce::Rectangle<int> layerSelector;
    PanelControlsPresentation::VerticalButtonPair membership;
};

CurveViewportPresentation viewport(float padding = static_cast<float>(GuideCurveMesh::padding));
std::array<Slider, 3> sliders();
PanelControlsPresentation::Spec controlSlots();
Controls controls(int width, int height);
juce::String pointerCoordinates(float worldX, float worldY, double padding);

}
