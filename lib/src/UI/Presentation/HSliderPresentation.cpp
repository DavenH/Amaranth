#include <algorithm>
#include <cmath>
#include <limits>

#include "HSliderPresentation.h"

namespace HSliderPresentation {
namespace {

double positionFor(const Input& input) {
    return input.horizontal ? input.width * (input.value / input.maximum) :
                              input.height * (1 - input.value / input.maximum);
}

Background backgroundFor(const Input& input) {
    return {
        input.enabled,
        Asset::Blackground,
        { 0, 0, input.width, input.height },
        { input.horizontal, (input.horizontal ? input.height : input.width) / 2 + 1,
          2, float(input.horizontal ? input.width : input.height), juce::Colours::black }
    };
}

Fill fillFor(const Input& input) {
    const int maxSize = input.horizontal ? input.width : input.height;
    const int start = std::min(std::max(sliderPosition(input), 0), maxSize - 1);
    juce::Rectangle<int> interior(0, 0, input.width, input.height);
    interior.reduce(2, 2);

    Fill fill;
    fill.bounds = input.horizontal ? interior.removeFromLeft(start) : interior.removeFromBottom(input.height - start);
    fill.gradientStart = { 0.f, 0.f };
    fill.gradientEnd = { input.horizontal ? 0.f : float(input.width), input.horizontal ? float(input.height) : 0.f };
    fill.stops = {{
        { 0.0f, input.colour.withAlpha(0.85f) },
        { 0.25f, input.colour.withAlpha(0.48f) },
        { 0.75f, input.colour.withAlpha(0.48f) },
        { 1.0f, input.colour.withAlpha(0.85f) }
    }};
    fill.opacity = 0.5f;
    return fill;
}

Text textFor(const Input& input) {
    Text text;
    text.baseline = input.horizontal ? juce::Point<int>(input.width - input.labelWidth - 4, input.height / 2 + 3) :
                                      juce::Point<int>(input.width / 2 - 2, 5);
    text.rotationRadians = input.horizontal ? 0.f : juce::MathConstants<float>::halfPi;
    text.ink = juce::Colour::greyLevel(input.horizontal ? 0.6f : 0.65f);
    return text;
}

Border borderFor(const Input& input) {
    Border border;
    border.bounds = { 0, 0, input.width - 1, input.height - 1 };
    border.thickness = 1.f;
    border.translation = { 0.5f, 0.5f };
    border.ink = juce::Colours::black;
    return border;
}

Feedback feedbackFor(const Input& input) {
    Feedback feedback;
    feedback.visible = input.feedbackVisible;
    // The original four-float Colour constructor is HSV, not RGB.
    feedback.ink = input.feedbackValue > 1.f ? juce::Colour(0.95f, 0.75f, 0.35f, 1.0f) : juce::Colours::grey;
    const float drawnValue = juce::jlimit(0.f, 1.f, input.feedbackValue);

    if (input.horizontal) {
        const float left = input.width * drawnValue + 0.5f;
        feedback.bounds = { left, 2.f, 2.f, float(input.height) - 4.f };
    } else {
        const float top = (input.height - 1) * drawnValue + 1.5f;
        feedback.bounds = { 2.f, input.height + 1 - top, float(input.width) - 4.f, 2.f };
    }

    return feedback;
}

}

juce::Colour defaultColour() {
    // Original Color(1.f, 0.75f, 0.26f) truncates RGB channels rather than rounding.
    return { 255, 191, 66 };
}

bool hasDefinedPosition(const Input& input) {
    if (input.width < 0 || input.height < 0 || input.maximum == 0
            || !std::isfinite(input.maximum) || !std::isfinite(input.value)) {
        return false;
    }
    const double position = positionFor(input);
    return std::isfinite(position) && position > double(std::numeric_limits<int>::min()) - 1.0
            && position < double(std::numeric_limits<int>::max()) + 1.0;
}

int sliderPosition(const Input& input) {
    return int(positionFor(input));
}

int inputInset(int width, int height) {
    return std::min({ 7, height / 2, width / 2 }) + 2;
}

Background firstPass(const Input& input) {
    return backgroundFor(input);
}

SecondPass secondPass(const Input& input) {
    return { fillFor(input), textFor(input), borderFor(input), feedbackFor(input) };
}

Result calculate(const Input& input) {
    return { firstPass(input), secondPass(input) };
}

}
