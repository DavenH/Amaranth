#pragma once

#include <array>
#include <optional>

#include <Util/StringFunction.h>

#include "JuceHeader.h"

namespace MorphPanelPresentation {

inline constexpr int iconSize = 24;
inline constexpr int expandedCalloutWidth = 76;

struct TitleAnchor {
    int left {};
    int width {};
    int baselineY {};

    juce::Point<int> baseline(float textWidth) const;
};

struct Rule {
    juce::Rectangle<int> bounds;
    juce::Colour fill;
    juce::Colour outline;
};

struct Backdrop {
    juce::Rectangle<int> bounds;
    juce::Point<float> centre;
    juce::Point<float> edge;
    juce::Colour inner;
    juce::Colour outer;
};

struct Layout {
    // Time, red, blue, pan; callouts/titles are axis, cube range, link.
    std::array<juce::Rectangle<int>, 4> sliders;
    juce::Rectangle<int> cube;
    std::array<juce::Rectangle<int>, 3> callouts;
    juce::Rectangle<int> slidersArea;
    std::array<Rule, 3> rules;
    TitleAnchor positionTitle;
    std::array<TitleAnchor, 3> calloutTitles;
    Backdrop backdrop;
};

Layout layout(int width, int height);
StringFunction valueFormat(int index);
juce::String message(int index);
juce::String description(int index, double value);

enum class PolicyAction {
    PrimaryTime, PrimaryRed, PrimaryBlue, LinkTime, LinkRed, LinkBlue, RedStart, RedEnd, BlueStart, BlueEnd
};

struct PolicyShortcut {
    PolicyAction action;
    int dimension;
    bool togglesLink;
    const char* label;
    const char* description;
    const char* category;
    std::array<int, 2> keys;
    int keyCount;
    int modifiers {};
    std::optional<float> position;
};

const std::array<PolicyShortcut, 10>& policyShortcuts();
const PolicyShortcut& policyShortcut(PolicyAction action);
const PolicyShortcut* policyShortcut(const juce::KeyPress& key);

struct NavigationKey {
    int key {};
    int modifiers {};
    int dimension {};

    float position(float current, float waveformSpan) const;
};

struct NavigationCommand {
    const char* label;
    const char* description;
    const char* category;
};

NavigationKey navigationCommandKey(const juce::KeyPress& key);
const NavigationCommand& navigationCommand();
const std::array<NavigationKey, 12>& navigationKeys();
const NavigationKey* navigationKey(const juce::KeyPress& key);

}
