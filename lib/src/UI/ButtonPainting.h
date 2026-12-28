#pragma once

#include "Presentation/TextButtonPresentation.h"

namespace Amaranth {

inline void paintButtonBackground(juce::Graphics& graphics, juce::Button& button, bool hovered) {
    TextButtonPresentation::paint(graphics, TextButtonPresentation::frame(
            button.getWidth(), button.getHeight(), hovered,
            button.getProperties().contains("inactive"), button.hasKeyboardFocus(true)));
}

inline void paintButtonText(juce::Graphics& graphics, juce::TextButton& button) {
    TextButtonPresentation::paintText(graphics, TextButtonPresentation::text(
            button.getWidth(), button.getHeight(), button.isEnabled()), button.getButtonText());
}

}
