#include "TextEditorPresentation.h"

namespace TextEditorPresentation {

Colours defaultColours() {
    const auto text = juce::Colour::greyLevel(0.7f);
    return { juce::Colour::greyLevel(0.13f), text, juce::Colours::grey, juce::Colours::black,
             text, juce::Colour(130, 150, 180), juce::Colours::orange, juce::Colour(0x38000000) };
}

Outline outline(int width, int height, bool enabled, bool focused, bool readOnly,
                juce::Colour normalInk, juce::Colour focusedInk, juce::Colour shadowInk) {
    Outline result;
    result.enabled = enabled;
    if (!enabled) {
        return result;
    }
    focused = focused && !readOnly;
    const auto ink = focused ? focusedInk : normalInk;
    result.fills[0] = { { 0, 0, width, 1 }, ink };
    result.fills[1] = { { 0, height - 1, width, 1 }, ink };
    result.fills[2] = { { 0, 1, 1, height - 2 }, ink };
    result.fills[3] = { { width - 1, 1, 1, height - 2 }, ink };

    shadowInk = shadowInk.withMultipliedAlpha(focused ? 0.75f : 1.f);
    // LookAndFeel_V2::drawBevel(..., 3, shadow, shadow, false, true), unchanged
    // descending order and side alpha. No gradient is applied by that call.
    std::size_t fill = 4;
    for (int inset = 3; --inset >= 0;) {
        result.fills[fill++] = { { inset, inset, width - inset * 2, 1 }, shadowInk };
        result.fills[fill++] = { { inset, inset + 1, 1, height - inset * 2 - 2 },
                                shadowInk.withMultipliedAlpha(0.75f) };
        result.fills[fill++] = { { inset, height - inset - 1, width - inset * 2, 1 }, shadowInk };
        result.fills[fill++] = { { width - inset - 1, inset + 1, 1, height - inset * 2 - 2 },
                                shadowInk.withMultipliedAlpha(0.75f) };
    }
    return result;
}

void paintOutline(juce::Graphics& graphics, const Outline& outline) {
    if (!outline.enabled) {
        return;
    }
    for (const auto& fill : outline.fills) {
        graphics.setColour(fill.ink);
        graphics.fillRect(fill.bounds);
    }
}

}
