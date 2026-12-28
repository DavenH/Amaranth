#pragma once

#include <array>
#include <optional>

namespace FileMenuPresentation {

inline constexpr const char* title = "File";
inline constexpr int newCommandId = 0x2000;
inline constexpr int openCommandId = 0x2001;
inline constexpr int saveCommandId = 0x2002;
inline constexpr int saveAsCommandId = 0x2003;

inline constexpr const char* saveTitle = "Save Current Preset";
inline constexpr const char* saveMessage = "Do you want to save your work?";
inline constexpr const char* dontSaveLabel = "Don't Save";
inline constexpr const char* cancelLabel = "Cancel";
inline constexpr const char* revertTitle = "Revert Current Preset";
inline constexpr const char* revertMessage = "Please confirm you'd like to revert";
inline constexpr const char* revertLabel = "Revert";

enum class Action { New, Open, Save, SaveAs, Revert, LoadSample, LoadMultiSample, UnloadSample, Exit };
inline constexpr std::array<int, 9> menuIds { 1, 2, 3, 4, 5, 6, 7, 8, 10 };

struct Command {
    Action action;
    int menuId;
    int commandId;
    const char* label;
    const char* description;
    const char* category;
    char key;
    bool shift;
};

const std::array<Command, 9>& commands();
const Command& command(Action action);
const Command* commandForId(int commandId);
const std::array<std::optional<Action>, 13>& rows();
const char* saveAction(bool canSaveOverCurrent);

}
