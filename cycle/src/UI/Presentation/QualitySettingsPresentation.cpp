#include <UI/Presentation/ComboBoxPresentation.h>
#include <UI/Presentation/PopupMenuPresentation.h>

#include "QualitySettingsPresentation.h"

namespace QualitySettingsPresentation {

Frame layout(juce::Rectangle<int> bounds) {
    bounds.reduce(64, 48);
    if (bounds.getWidth() > 900) {
        bounds = bounds.withSizeKeepingCentre(900, bounds.getHeight());
    }
    const int labelWidth = juce::jlimit(220, 320, bounds.getWidth() / 3);
    const int controlWidth = (bounds.getWidth() - labelWidth - 64) / 2;
    Frame frame;
    frame.audioTitle = bounds.removeFromTop(28);
    bounds.removeFromTop(16);
    auto header = bounds.removeFromTop(24);
    header.removeFromLeft(labelWidth + 32);
    frame.realtimeTitle = header.removeFromLeft(controlWidth);
    header.removeFromLeft(32);
    frame.renderTitle = header.removeFromLeft(controlWidth);
    bounds.removeFromTop(8);
    for (int index = 0; index < 3; ++index) {
        auto row = bounds.removeFromTop(34);
        frame.labels[static_cast<std::size_t>(index)] = row.removeFromLeft(labelWidth);
        row.removeFromLeft(32);
        const auto first = row.removeFromLeft(controlWidth).withSizeKeepingCentre(controlWidth, controlHeight);
        if (index == 0) {
            frame.controls[0] = first;
        } else if (index == 1) {
            frame.controls[3] = first;
        } else {
            frame.controls[2] = first;
        }
        if (index < 2) {
            row.removeFromLeft(32);
            frame.controls[index == 0 ? 1 : 4] = row.removeFromLeft(controlWidth)
                    .withSizeKeepingCentre(controlWidth, controlHeight);
        }
        bounds.removeFromTop(12);
    }
    bounds.removeFromTop(10);
    frame.modulationTitle = bounds.removeFromTop(28);
    bounds.removeFromTop(16);
    auto smoothing = bounds.removeFromTop(34);
    frame.labels[3] = smoothing.removeFromLeft(labelWidth);
    smoothing.removeFromLeft(32);
    frame.smoothing = smoothing.removeFromLeft(28).withSizeKeepingCentre(22, 22);
    return frame;
}

juce::Point<int> popupChoiceSize(const juce::String& text, int width, int height) {
    const auto combo = ComboBoxPresentation::frame(width, height, {});
    const juce::Font font { juce::FontOptions(17.f) };
    return PopupMenuPresentation::idealSize(text, false, combo.textBounds.getHeight(), font);
}

}
