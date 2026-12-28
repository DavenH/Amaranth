#include <stdexcept>

#include "VertexPropertiesPresentation.h"

namespace VertexPropertiesPresentation {
namespace {

void placeGuide(Layout& layout, int dimension, juce::Rectangle<int> bounds, int rowHeight) {
    layout.guideRects[static_cast<std::size_t>(dimension)] = bounds.removeFromLeft(juce::jmax(24, rowHeight));
    bounds.removeFromLeft(2);
    const int size = juce::jmin(bounds.getWidth(), bounds.getHeight());
    layout.gainRects[static_cast<std::size_t>(dimension)] = { bounds.getX(), bounds.getY(), size, size };
}

}

const RowSpec& row(int dimension) {
    static const std::array<RowSpec, Vertex::numElements> rows {{
        { "time", "Time" },
        { "phase", "Phase" },
        { "amp", "Amplitude" },
        { "red", "Red-range value" },
        { "blue", "Blue-range Value" },
        { "curve", "Curve Sharpness" }
    }};
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)) {
        throw std::out_of_range("VertexPropertiesPresentation::row");
    }
    return rows[static_cast<std::size_t>(dimension)];
}

const GuideControlSpec& guideControl() {
    static const GuideControlSpec spec;
    return spec;
}

std::vector<GuideChoice> guideChoices(int count) {
    std::vector<GuideChoice> result { { " ", nullGuideId, -1 } };
    for (int channel = 0; channel < count; ++channel) {
        result.push_back({ juce::String(channel + 1), channel + nullGuideId + 1, channel });
    }
    return result;
}

int guideId(int channel) {
    return channel < 0 ? nullGuideId : channel + nullGuideId + 1;
}

int guideChannel(int id) {
    return id == nullGuideId ? -1 : id - nullGuideId - 1;
}

GuideAxes guideAxes(int dimension) {
    if (dimension == Vertex::Time) {
        return { Vertex::Amp, Vertex::Phase };
    }
    if (dimension == Vertex::Red || dimension == Vertex::Blue) {
        return { Vertex::Phase, dimension };
    }
    return { dimension, Vertex::Time };
}

juce::String guideHelp(int dimension, const juce::StringArray& names) {
    const auto axes = guideAxes(dimension);
    return "Set guide curve for " + names[axes.source] + " versus " + names[axes.destination];
}

const StringFunction& gainFormat(bool withUnit) {
    static const auto value = StringFunction(1).mul(2.f).sub(1.f).mul(30.f);
    static const auto console = value.withPostString(" dB");
    return withUnit ? console : value;
}

juce::String gainText(double value, bool withUnit) {
    auto format = gainFormat(withUnit);
    return format.toString(value);
}

juce::Colour background() {
    return juce::Colour::greyLevel(0.16f);
}

Layout layout(int width, int height) {
    Layout result;
    const int rowHeight = (height - 32) / 7;
    const int rightSize = rowHeight * 2 + 4;
    auto bounds = juce::Rectangle<int>(0, 0, width, height).reduced(0, 4);
    bounds.removeFromLeft(4);
    bounds.removeFromTop(5);
    bounds.removeFromTop(10);
    auto guideBounds = bounds.removeFromRight(rightSize);
    bounds.removeFromRight(4);
    for (int dimension : displayOrder) {
        result.scalarRects[static_cast<std::size_t>(dimension)] = bounds.removeFromTop(rowHeight);
        const auto rowBounds = guideBounds.removeFromTop(rowHeight);
        if (dimension != Vertex::Time) {
            placeGuide(result, dimension, rowBounds, rowHeight);
        }
        bounds.removeFromTop(2);
        guideBounds.removeFromTop(2);
    }
    placeGuide(result, Vertex::Time, guideBounds.removeFromTop(rowHeight), rowHeight);
    result.sliderArea = { result.scalarRects[Vertex::Time].getPosition(),
                          result.scalarRects[Vertex::Curve].getBottomRight() };
    result.guideArea = { result.guideRects[Vertex::Red].getPosition(),
                         result.guideRects[Vertex::Time].getBottomRight() };
    result.gainArea = { result.gainRects[Vertex::Red].getPosition(),
                        result.gainRects[Vertex::Time].getBottomRight() };
    result.componentOutline = result.guideRects[Vertex::Time]
            .withX(result.scalarRects[Vertex::Time].getX())
            .withWidth(result.scalarRects[Vertex::Time].getWidth());
    return result;
}

Labels labels(const Layout& layout, const juce::String& componentText, const MeasureText& measure) {
    Labels result;
    const auto& time = layout.scalarRects[Vertex::Time];
    const auto& curve = layout.scalarRects[Vertex::Curve];
    const auto& guide = layout.guideRects[Vertex::Red];
    const auto& gain = layout.gainRects[Vertex::Red];
    result.title.value = "vertex params";
    result.title.baseline = { int(time.getCentreX() - measure(result.title.value) / 2), time.getY() - 5 };
    result.component.value = componentText;
    result.component.baseline = { curve.getX() + (curve.getWidth() - int(measure(componentText)) - 5),
                                  curve.getY() + curve.getHeight() * 3 / 2 + 5 };
    result.component.shadow = false;
    result.guideTop.value = "GUIDE";
    result.guideBottom.value = guide.getWidth() < 20 ? "CV" : "CURVE";
    result.gain.value = guide.getWidth() < 20 ? "gn" : "gain";
    const int guideX = int(time.getRight() + 1 + (guide.getWidth() - measure(result.guideTop.value)) / 2);
    const int gainX = int(guide.getRight() + 1 + (gain.getWidth() - measure(result.gain.value)) / 2);
    result.guideTop.baseline = { guideX + 14, time.getY() - 7 };
    result.guideBottom.baseline = { guideX, time.getY() + 4 };
    result.gain.baseline = { gainX, time.getY() + 4 };
    return result;
}

juce::String curveCaption(bool guideGain) {
    return guideGain ? "Dfrm gain" : "curve";
}

juce::String componentCaption(bool applicable) {
    return applicable ? "component curve" : "--";
}

}
