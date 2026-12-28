#pragma once

#include <array>
#include <optional>

namespace TransportMenuPresentation {

inline constexpr const char* title = "Transport";

enum class Action { TogglePlayback, Start, End, PreviousPreset, NextPreset, PresetBrowser };
enum class Key { None, Space, Return, Home, End, Rewind, FastForward, P };

struct Command {
    Action action;
    const char* label;
    const char* description;
    const char* category;
    std::array<Key, 2> keys;
    int keyCount;
};

const std::array<Command, 6>& commands();
const Command& command(Action action);
const std::array<std::optional<Action>, 8>& rows();

}
