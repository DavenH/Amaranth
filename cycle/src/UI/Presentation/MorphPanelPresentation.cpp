#include <Curve/Mesh/Vertex.h>
#include <Util/NumberUtils.h>

#include "MorphPanelPresentation.h"

namespace MorphPanelPresentation {
namespace {

Backdrop backdropFor(int width, int height) {
    juce::Rectangle<int> bounds(0, 0, width, height);
    const auto gradient = bounds.removeFromRight(140).removeFromTop(120);
    const auto ink = juce::Colour::greyLevel(0.05f);
    return { gradient, { float(gradient.getRight() - 10), float(gradient.getY()) },
             { float(gradient.getX()), float(gradient.getY()) }, ink, ink.withAlpha(0.f) };
}

std::array<Rule, 3> rulesFor(const std::array<juce::Rectangle<int>, 4>& sliders) {
    const std::array<juce::Colour, 3> colours {{
        juce::Colour(0.95f, 0.7f, 0.4f, 0.7f),
        juce::Colour(0.11f, 0.7f, 0.45f, 0.7f),
        juce::Colour(0.65f, 0.7f, 0.65f, 0.7f)
    }};
    const std::array<int, 3> order {{ 1, 0, 2 }};
    std::array<Rule, 3> rules;
    for (int i = 0; i < 3; ++i) {
        const auto& slider = sliders[order[i]];
        rules[i] = { { slider.getRight() + 2, slider.getY(), 4, slider.getHeight() },
                     colours[i], colours[i].brighter(0.05f) };
    }
    return rules;
}

}

juce::Point<int> TitleAnchor::baseline(float textWidth) const {
    return { left + int((width - textWidth) / 2), baselineY };
}

Layout layout(int width, int height) {
    Layout result;
    juce::Rectangle<int> sliderBounds(0, 0, width, height);
    sliderBounds.reduce(5, 5);
    auto iconBounds = sliderBounds.removeFromBottom(45);
    result.cube = sliderBounds.removeFromRight(130).expanded(10, 10);
    result.cube.removeFromLeft(15);
    sliderBounds.removeFromTop(13);

    const int sliderHeight = int((sliderBounds.getHeight() - 3 * 3) / float(4));
    for (auto& slider : result.sliders) {
        slider = sliderBounds.removeFromTop(sliderHeight);
        slider.removeFromRight(8);
        sliderBounds.removeFromTop(3);
    }
    result.slidersArea = { result.sliders[0].getTopLeft(), result.sliders[2].getBottomRight() };

    iconBounds.removeFromLeft(3);
    iconBounds.removeFromTop(20);
    result.callouts[0] = iconBounds.removeFromLeft(expandedCalloutWidth);
    result.callouts[2] = iconBounds.removeFromRight(expandedCalloutWidth);
    iconBounds.reduce((iconBounds.getWidth() - expandedCalloutWidth) / 2, 0);
    result.callouts[1] = iconBounds;
    for (int i = 0; i < 3; ++i) {
        result.calloutTitles[i] = { result.callouts[i].getX(), 3 * iconSize, result.callouts[i].getY() - 5 };
    }

    // The original title centres in the slider width without adding its left inset.
    result.positionTitle = { 0, result.sliders[0].getWidth(), result.sliders[0].getY() - 5 };
    result.rules = rulesFor(result.sliders);
    result.backdrop = backdropFor(width, height);
    return result;
}

StringFunction valueFormat(int index) {
    return index == 3 ? StringFunction() : StringFunction(2);
}

juce::String message(int index) {
    const juce::String messages[] {
        "Time range view position",
        "Red range view position",
        "Blue range view position",
        "Pan view position (0 = left, 1 = right)"
    };
    return index >= 0 && index < 4 ? messages[index] : juce::String();
}

juce::String description(int index, double value) {
    if (index < 0 || index >= 4) {
        return {};
    }
    return valueFormat(index).toString(value) + " - " + message(index);
}

const std::array<PolicyShortcut, 10>& policyShortcuts() {
    static const std::array<PolicyShortcut, 10> result {{
        { PolicyAction::PrimaryTime, Vertex::Time, false, "Time dimension", "Use the time dimension.", "Morph",
                { '1', 0 }, 1 },
        { PolicyAction::PrimaryRed, Vertex::Red, false, "Red dimension", "Use the red dimension.", "Morph",
                { '2', 0 }, 1 },
        { PolicyAction::PrimaryBlue, Vertex::Blue, false, "Blue dimension", "Use the blue dimension.", "Morph",
                { '3', 0 }, 1 },
        { PolicyAction::LinkTime, Vertex::Time, true, "Toggle yellow link", "Toggle yellow vertex linking.", "Edit",
                { 't', '7' }, 2 },
        { PolicyAction::LinkRed, Vertex::Red, true, "Toggle red link", "Toggle red vertex linking.", "Edit",
                { 'k', '8' }, 2 },
        { PolicyAction::LinkBlue, Vertex::Blue, true, "Toggle blue link", "Toggle blue vertex linking.", "Edit",
                { 'm', '9' }, 2 },
        { PolicyAction::RedStart, Vertex::Red, false, "Red to start", "Move red morph to start.", "Morph",
                { juce::KeyPress::homeKey, 0 }, 1, juce::ModifierKeys::shiftModifier, 0.f },
        { PolicyAction::RedEnd, Vertex::Red, false, "Red to end", "Move red morph to end.", "Morph",
                { juce::KeyPress::endKey, 0 }, 1, juce::ModifierKeys::shiftModifier, 1.f },
        { PolicyAction::BlueStart, Vertex::Blue, false, "Blue to start", "Move blue morph to start.", "Morph",
                { juce::KeyPress::homeKey, 0 }, 1, juce::ModifierKeys::commandModifier, 0.f },
        { PolicyAction::BlueEnd, Vertex::Blue, false, "Blue to end", "Move blue morph to end.", "Morph",
                { juce::KeyPress::endKey, 0 }, 1, juce::ModifierKeys::commandModifier, 1.f }
    }};
    return result;
}

const PolicyShortcut& policyShortcut(PolicyAction action) {
    return policyShortcuts().at(static_cast<std::size_t>(action));
}

const PolicyShortcut* policyShortcut(const juce::KeyPress& key) {
    for (const auto& shortcut : policyShortcuts()) {
        for (int index = 0; index < shortcut.keyCount; ++index) {
            if (key == juce::KeyPress(shortcut.keys[std::size_t(index)], juce::ModifierKeys(shortcut.modifiers), 0)) {
                return &shortcut;
            }
        }
    }
    return nullptr;
}

float NavigationKey::position(float current, float waveformSpan) const {
    const float increment = (key == juce::KeyPress::pageUpKey || key == juce::KeyPress::pageDownKey)
            ? 0.15f * waveformSpan : 0.005f * waveformSpan;
    const float direction = (key == juce::KeyPress::pageUpKey || key == juce::KeyPress::leftKey) ? -1.f : 1.f;
    float newPosition = current + direction * increment;
    NumberUtils::constrain(newPosition, 0.f, 1.f);
    return newPosition;
}

NavigationKey navigationCommandKey(const juce::KeyPress& key) {
    const auto modifiers = key.getModifiers();
    return { key.getKeyCode(), modifiers.getRawFlags(), modifiers.isCommandDown() ? Vertex::Blue
            : modifiers.isShiftDown() ? Vertex::Red : Vertex::Time };
}

const NavigationCommand& navigationCommand() {
    static constexpr NavigationCommand result { "Navigate morph", "Move the current morph position.", "Morph" };
    return result;
}

const std::array<NavigationKey, 12>& navigationKeys() {
    static const auto result = [] {
        std::array<NavigationKey, 12> keys {};
        std::size_t index {};
        for (const auto modifiers : { juce::ModifierKeys(), juce::ModifierKeys(juce::ModifierKeys::shiftModifier),
                juce::ModifierKeys(juce::ModifierKeys::commandModifier) }) {
            for (const int key : { juce::KeyPress::pageUpKey, juce::KeyPress::pageDownKey,
                    juce::KeyPress::leftKey, juce::KeyPress::rightKey }) {
                keys[index++] = navigationCommandKey(juce::KeyPress(key, modifiers, 0));
            }
        }
        return keys;
    }();
    return result;
}

const NavigationKey* navigationKey(const juce::KeyPress& key) {
    for (const auto& navigation : navigationKeys()) {
        if (key == juce::KeyPress(navigation.key, juce::ModifierKeys(navigation.modifiers), 0)) {
            return &navigation;
        }
    }
    return nullptr;
}

}
