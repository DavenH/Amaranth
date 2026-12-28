#include "FileMenuPresentation.h"

namespace FileMenuPresentation {

const std::array<Command, 9>& commands() {
    static constexpr std::array<Command, 9> result {{
        { Action::New, menuIds[0], newCommandId, "New", "Create a new preset.", title, 'n', false },
        { Action::Open, menuIds[1], openCommandId, "Open", "Open a preset.", title, 'o', false },
        { Action::Save, menuIds[2], saveCommandId, "Save", "Save the current preset.", title, 's', false },
        { Action::SaveAs, menuIds[3], saveAsCommandId, "Save as...", "Save the current preset under a new name.", title, 's', true },
        { Action::Revert, menuIds[4], 0, "Revert to saved", "", title, 0, false },
        { Action::LoadSample, menuIds[5], 0, "Load reference sample...", "", title, 0, false },
        { Action::LoadMultiSample, menuIds[6], 0, "Load multisample...", "", title, 0, false },
        { Action::UnloadSample, menuIds[7], 0, "Unload sample", "", title, 0, false },
        { Action::Exit, menuIds[8], 0, "Exit", "", title, 0, false }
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

const std::array<std::optional<Action>, 13>& rows() {
    static constexpr std::array<std::optional<Action>, 13> result {{
        Action::New, Action::Open, std::nullopt, Action::Save, Action::SaveAs, std::nullopt,
        Action::Revert, std::nullopt, Action::LoadSample, Action::LoadMultiSample,
        Action::UnloadSample, std::nullopt, Action::Exit
    }};
    return result;
}

const char* saveAction(bool canSaveOverCurrent) {
    return canSaveOverCurrent ? "Save" : "Save As...";
}

}
