#include <UI/Presentation/FileBrowserPresentation.h>

#include "PresetFileChooserPresentation.h"

namespace PresetFileChooserPresentation {

Frame frame(int width, int height, float headerHeight) {
    constexpr int buttonHeight = 26;
    constexpr int buttonWidth = 110;
    constexpr int detailsHeight = 200;
    const int boxWidth = int(juce::jmin(width * 0.75f, 220.f));
    juce::Rectangle<int> area(0, 0, width, height);
    Frame result;
    result.header = area.reduced(6).removeFromTop(int(headerHeight));
    area.removeFromTop(juce::roundToInt(headerHeight) + 10);
    result.browser = area.removeFromTop(area.getHeight() - buttonHeight - detailsHeight - 20);
    result.browserBackground = result.browser.reduced(8, 30);
    auto details = area.removeFromTop(detailsHeight);
    details.removeFromTop(20);
    result.detailsTitle = details.removeFromTop(30);
    for (auto& editor : result.editors) {
        editor = { (width - boxWidth) / 2, details.getY(), boxWidth, buttonHeight };
        details.removeFromTop(30);
    }
    const char* captions[] { "Tags", "Author", "Pack" };
    for (std::size_t index = 0; index < result.labels.size(); ++index) {
        result.labels[index] = FileBrowserPresentation::attachedLabel(result.editors[index], captions[index]);
    }
    auto buttons = area.reduced(16, 10);
    result.cancel = buttons.removeFromRight(buttonWidth);
    buttons.removeFromRight(16);
    result.accept = buttons.removeFromRight(buttonWidth);
    result.newFolder = buttons.removeFromLeft(buttonWidth);
    return result;
}

Style style() {
    return {};
}

void paintBackground(juce::Graphics& graphics, const Frame& frame, const juce::TextLayout& header,
                     juce::Colour headerInk) {
    graphics.setColour(headerInk);
    header.draw(graphics, frame.header.toFloat());
    graphics.setColour(style().browserBackground);
    graphics.fillRect(frame.browserBackground);
}

}
