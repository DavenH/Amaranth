#include "ConsolePresentation.h"

namespace ConsolePresentation {

Frame frame(int width, int height, const ConsoleState::Snapshot& snapshot, bool plugin) {
    if (plugin) {
        width -= 28;
    }

    Frame result;
    result.message = { 5, 0, width - 120, height };
    result.keys = { 0, 0, width - 40, height };
    const float dividerX = float(width) - 36.5f;
    result.divider = { dividerX, 2.f, dividerX, float(height - 2) };
    result.background = juce::Colour::greyLevel(0.09f);
    result.messageInk = juce::Colour(1.f, 0.f, 0.8f, snapshot.opacity);
    result.keysInk = juce::Colour::greyLevel(0.4f);
    result.dividerInk = juce::Colour::greyLevel(0.27f);

    if (snapshot.usage.left) {
        result.mouseParts.push_back({ { width - 31, -1, 11, 25 }, { 37, 0, 11, 25 } });
    }

    if (snapshot.usage.scroll) {
        result.mouseParts.push_back({ { width - 20, 0, 6, 6 }, { 48, 0, 6, 6 } });
        result.mouseParts.push_back({ { width - 20, 15, 6, 6 }, { 48, 15, 6, 6 } });
    }

    if (snapshot.usage.middle) {
        result.mouseParts.push_back({ { width - 20, 7, 6, 8 }, { 48, 7, 6, 8 } });
    }

    if (snapshot.usage.right) {
        result.mouseParts.push_back({ { width - 14, -1, 11, 25 }, { 54, 0, 11, 25 } });
    }

    return result;
}

void draw(juce::Graphics& graphics, const juce::Image& mouseparts, const ConsoleState::Snapshot& snapshot,
          int width, int height, bool plugin) {
    const auto layout = frame(width, height, snapshot, plugin);
    graphics.setFont(layout.fontHeight);
    graphics.setColour(layout.background);
    graphics.fillAll();

    for (int i = 0; i < width / 2 + 1; ++i) {
        graphics.drawVerticalLine(i * 2, 0.f, float(height));
    }

    graphics.setColour(layout.messageInk);
    graphics.drawFittedText(snapshot.text, layout.message, juce::Justification::centredLeft, 1);

    graphics.setOpacity(1.f);
    graphics.setColour(layout.keysInk);
    graphics.drawFittedText(snapshot.keys, layout.keys, juce::Justification::centredRight, 1);

    graphics.setColour(layout.dividerInk);
    graphics.drawLine(layout.divider);
    graphics.setOpacity(layout.mouseOpacity);

    for (const auto& part : layout.mouseParts) {
        const auto& destination = part.destination;
        const auto& source = part.source;
        graphics.drawImage(mouseparts, destination.getX(), destination.getY(),
                           destination.getWidth(), destination.getHeight(),
                           source.getX(), source.getY(), source.getWidth(), source.getHeight(), false);
    }
}

}
