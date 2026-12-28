#pragma once

#include <array>
#include <functional>
#include <vector>

#include "../../Curve/Mesh/Vertex.h"
#include "../../Util/StringFunction.h"

namespace VertexPropertiesPresentation {

inline constexpr std::array<int, Vertex::numElements> displayOrder {
    Vertex::Time, Vertex::Red, Vertex::Blue, Vertex::Phase, Vertex::Amp, Vertex::Curve
};

inline constexpr int nullGuideId = 1;

struct GuideChoice {
    juce::String label;
    int id {};
    int channel { -1 };
};

struct GuideControlSpec {
    double minimum {};
    double maximum { 1.0 };
    double reset { 0.5 };
    juce::Colour colour { juce::Colour::greyLevel(0.4f) };
    bool drawValueText {};
    bool indexed { true };
    bool compact { true };
    juce::String help { "Guide curve gain" };
};

struct GuideAxes {
    int source;
    int destination;
};

struct RowSpec {
    juce::String initialName;
    juce::String help;
    double minimum {};
    double maximum { 1.0 };
    double keyboardStep { 0.01 };
};

struct Layout {
    std::array<juce::Rectangle<int>, Vertex::numElements> scalarRects;
    // Time is the bottom component-curve row; its scalar row has no guide/gain.
    std::array<juce::Rectangle<int>, Vertex::numElements> guideRects;
    std::array<juce::Rectangle<int>, Vertex::numElements> gainRects;
    juce::Rectangle<int> sliderArea;
    juce::Rectangle<int> guideArea;
    juce::Rectangle<int> gainArea;
    juce::Rectangle<int> componentOutline;
};

struct Text {
    juce::String value;
    juce::Point<int> baseline;
    float brightness { 0.65f };
    bool shadow { true };
    juce::Colour ink { juce::Colour::greyLevel(0.55f) };
};

struct Labels {
    Text title;
    Text component;
    Text guideTop;
    Text guideBottom;
    Text gain;
};

using MeasureText = std::function<float(const juce::String&)>;

const RowSpec& row(int dimension);
const GuideControlSpec& guideControl();
std::vector<GuideChoice> guideChoices(int count);
int guideId(int channel);
int guideChannel(int id);
GuideAxes guideAxes(int dimension);
juce::String guideHelp(int dimension, const juce::StringArray& names);
const StringFunction& gainFormat(bool withUnit = false);
juce::String gainText(double value, bool withUnit = false);
juce::Colour background();
Layout layout(int width, int height);
Labels labels(const Layout& layout, const juce::String& componentText, const MeasureText& measure);
juce::String curveCaption(bool guideGain);
juce::String componentCaption(bool applicable);

}
