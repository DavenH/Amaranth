#pragma once

#include <array>

#include "JuceHeader.h"

namespace AuthoringToolPresentation {

enum class Action { Selector, Pencil, Axe, Cycle };

struct Command {
    Action action;
    const char* label;
    const char* description;
    const char* category;
    int key;
    int tool;
};

const std::array<Command, 4>& commands();
const Command& command(Action action);
const Command* shortcut(const juce::KeyPress& key);

}
