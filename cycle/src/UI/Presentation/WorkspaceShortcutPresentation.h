#pragma once

#include <array>

#include "JuceHeader.h"

namespace WorkspaceShortcutPresentation {

enum class Action { ToggleSpectrumDomain, ShowEffects, ShowWaveform, SetAdditiveMode, SetFilterMode };

struct Command {
    Action action;
    const char* label;
    const char* description;
    const char* category;
    std::array<int, 2> keys;
    int keyCount;
    int modifiers;
};

const std::array<Command, 5>& commands();
const Command& command(Action action);
const Command* shortcut(const juce::KeyPress& key);

}
