#include "MidiKeyboardPresentation.h"

namespace MidiKeyboardPresentation {

juce::Range<float> keyPosition(int note, float keyWidth, bool vectorKeys) {
    jassert(note >= 0 && note < 128);
    constexpr float blackWidth = 0.7f;
    constexpr float positions[] {
        0.0f, 1 - blackWidth * 0.6f, 1.0f, 2 - blackWidth * 0.4f,
        2.0f, 3.0f, 4 - blackWidth * 0.7f, 4.0f, 5 - blackWidth * 0.5f,
        5.0f, 6 - blackWidth * 0.3f, 6.0f
    };
    constexpr float widths[] {
        1.0f, blackWidth, 1.0f, blackWidth, 1.0f, 1.0f,
        blackWidth, 1.0f, blackWidth, 1.0f, blackWidth, 1.0f
    };
    constexpr int offsets[] { 0, 1, 0, 0, 0, 0, 2, 0, 1, 0, 1, 0 };
    const int pitch = note % 12;
    const float pixelOffset = vectorKeys ? 0.0f : float(offsets[pitch]) + 0.5f;
    const float x = (note / 12) * 7.0f * keyWidth + positions[pitch] * keyWidth + pixelOffset;
    const float width = widths[pitch] * keyWidth + (vectorKeys ? 0.0f : 0.5f);
    return { x, x + width };
}

juce::String noteName(int note) {
    note -= 12;
    if (note < 0) {
        return {};
    }
    const char* letters[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String(letters[note % 12]) + juce::String(note / 12 - 1);
}

Layers keyLayers(juce::Rectangle<float> area, bool black, bool down, bool over,
                 bool highlighted, bool inRange, int imageHeight) {
    Layers result;
    const juce::Rectangle<int> destination(juce::roundToInt(area.getX()), juce::roundToInt(area.getY()),
            juce::roundToInt(area.getWidth()), juce::roundToInt(area.getHeight()));
    const auto append = [&](int atlasX, float opacity) {
        const juce::Rectangle<int> source(atlasX, imageHeight - destination.getHeight(),
                destination.getWidth(), destination.getHeight());
        result.items[size_t(result.count++)] = { destination, source, opacity };
    };
    append(black ? 0 : 8, 1.0f);
    if (down || over || highlighted) {
        append(down ? (black ? 40 : 48) : (black ? 20 : 28), black || highlighted ? 1.0f : 0.8f);
    }
    if (inRange) {
        append(black ? 40 : 48, 0.3f);
    }
    return result;
}

std::array<juce::Point<float>, 3> scrollArrow(int width, int height, bool up) {
    const float left = 3.0f;
    const float right = float(width) - 3.0f;
    const float top = 16.0f;
    const float bottom = float(height) - 16.0f;
    const float centre = float(height) * 0.5f;
    return up ? std::array<juce::Point<float>, 3> { { { left, top }, { left, bottom }, { right, centre } } }
              : std::array<juce::Point<float>, 3> { { { right, bottom }, { right, top }, { left, centre } } };
}

juce::Colour scrollInk(bool over, bool down) {
    return juce::Colour::greyLevel(0.5f).withAlpha(down ? 1.0f : over ? 0.6f : 0.25f);
}

juce::Colour scrollBackground() {
    return juce::Colour::greyLevel(0.12f);
}

void drawKey(juce::Graphics& graphics, const juce::Image& image, juce::Rectangle<float> area,
             bool black, bool down, bool over, bool highlighted, bool inRange) {
    if (image.isNull()) {
        return;
    }
    const auto layers = keyLayers(area, black, down, over, highlighted, inRange, image.getHeight());
    for (int index = 0; index < layers.count; ++index) {
        const auto& layer = layers.items[size_t(index)];
        graphics.setOpacity(layer.opacity);
        graphics.drawImage(image, layer.destination.getX(), layer.destination.getY(),
                layer.destination.getWidth(), layer.destination.getHeight(), layer.source.getX(),
                layer.source.getY(), layer.source.getWidth(), layer.source.getHeight(), false);
    }
    graphics.setOpacity(1.0f);
}

void drawScrollButton(juce::Graphics& graphics, int width, int height, bool over, bool down, bool up) {
    graphics.fillAll(scrollBackground());
    const auto points = scrollArrow(width, height, up);
    juce::Path arrow;
    arrow.startNewSubPath(points[0]);
    arrow.lineTo(points[1]);
    arrow.lineTo(points[2]);
    arrow.closeSubPath();
    graphics.setColour(scrollInk(over, down));
    graphics.fillPath(arrow);
}

}
