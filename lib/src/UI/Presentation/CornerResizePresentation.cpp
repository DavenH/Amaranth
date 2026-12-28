#include <cmath>

#include "CornerResizePresentation.h"

namespace CornerResizePresentation {

Frame frame(int width, int height) {
    Frame result;
    result.thickness = juce::jmin(width, height) * 0.075f;
    std::size_t index = 0;
    for (float portion = 0.f; portion < 1.f; portion += 0.3f) {
        auto& light = result.strokes[index++];
        light.ink = juce::Colours::lightgrey;
        light.line = { width * portion, height + 1.f, width + 1.f, height * portion };
        auto& dark = result.strokes[index++];
        dark.ink = juce::Colours::darkgrey;
        dark.line = { width * portion + result.thickness, height + 1.f,
                      width + 1.f, height * portion + result.thickness };
    }
    return result;
}

void paint(juce::Graphics& graphics, const Frame& frame) {
    for (const auto& stroke : frame.strokes) {
        graphics.setColour(stroke.ink);
        graphics.drawLine(stroke.line, frame.thickness);
    }
}

juce::Image rasterImage(int width, int height, float scale) {
    if (width <= 0 || height <= 0 || !(scale > 0.f) || !std::isfinite(scale)) {
        return {};
    }
    const auto pixels = juce::Rectangle<float>(0, 0, width * scale, height * scale).getSmallestIntegerContainer();
    juce::Image result(juce::Image::ARGB, pixels.getWidth(), pixels.getHeight(), true);
    juce::Graphics graphics(result);
    graphics.addTransform(juce::AffineTransform::scale(scale));
    paint(graphics, frame(width, height));
    return result;
}

}
