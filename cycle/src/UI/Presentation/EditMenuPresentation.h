#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace EditMenuPresentation {

inline constexpr const char* title = "Edit";
inline constexpr std::array<int, 4> commandIds { 0x2004, 0x2005, 0x2006, 0x2007 };
inline constexpr int settingsMenuId = 5;

enum class Action { Undo, Redo, EraseSelected, ExtrudeSelected, Settings };
enum class Key { None, Z, Delete, Backspace, E };

struct Command {
    Action action;
    int commandId;
    int menuId;
    const char* label;
    const char* description;
    const char* category;
    std::array<Key, 2> keys;
    int keyCount;
    bool command;
    bool shift;
};

const std::array<Command, 5>& commands();
const Command& command(Action action);
const Command* commandForId(int commandId);
const std::array<std::optional<Action>, 7>& rows();
std::string historyLabel(Action action, bool available, std::string_view description);

}
