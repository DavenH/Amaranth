#pragma once

#include <array>
#include <optional>

#include <App/CycleAudioOptions.h>

namespace AudioMenuPresentation {

inline constexpr const char* title = "Audio";

enum class Action {
    PitchBendRange,
    ModulationMatrix,
    Declick,
    BendRange2,
    BendRange6,
    BendRange12
};

struct Command {
    Action action;
    const char* label;
    int bendRange;
};

const std::array<Command, 6>& commands();
const Command& command(Action action);
const Command* commandForMenuId(int menuId);
bool checked(Action action, const CycleAudioOptions::Facts& facts);
const std::array<std::optional<Action>, 4>& rows();
const std::array<Action, 3>& ranges();

}
