#include "EditMenuPresentation.h"

namespace EditMenuPresentation {

const std::array<Command, 5>& commands() {
    static constexpr std::array<Command, 5> result {{
        { Action::Undo, commandIds[0], 0, "Undo", "Undo the previous edit.", title,
                { Key::Z, Key::None }, 1, true, false },
        { Action::Redo, commandIds[1], 0, "Redo", "Redo the previous edit.", title,
                { Key::Z, Key::None }, 1, true, true },
        { Action::EraseSelected, commandIds[2], 0, "Erase selected", "Erase selected vertices.", title,
                { Key::Delete, Key::Backspace }, 2, false, false },
        { Action::ExtrudeSelected, commandIds[3], 0, "Extrude selected", "Extrude selected vertices.", title,
                { Key::E, Key::None }, 1, false, false },
        { Action::Settings, 0, settingsMenuId, "Settings...", "", title,
                { Key::None, Key::None }, 0, false, false }
    }};
    return result;
}

const Command& command(Action action) {
    return commands().at(static_cast<std::size_t>(action));
}

const Command* commandForId(int commandId) {
    for (const auto& descriptor : commands()) {
        if (descriptor.commandId != 0 && descriptor.commandId == commandId) {
            return &descriptor;
        }
    }
    return nullptr;
}

const std::array<std::optional<Action>, 7>& rows() {
    static constexpr std::array<std::optional<Action>, 7> result {{
        Action::Undo, Action::Redo, std::nullopt, Action::EraseSelected,
        Action::ExtrudeSelected, std::nullopt, Action::Settings
    }};
    return result;
}

std::string historyLabel(Action action, bool available, std::string_view description) {
    std::string result(command(action).label);
    if (available) {
        result += " (";
        if (!description.empty()) {
            result.append(description.data(), description.size());
        }
        result += ')';
    }
    return result;
}

}
