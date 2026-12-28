#include <App/CycleAudioOptions.h>

#include "AudioMenuPresentation.h"

namespace AudioMenuPresentation {

const std::array<Command, 6>& commands() {
    static constexpr std::array<Command, 6> result {{
        { Action::PitchBendRange, "Pitch Bend Range", 0 },
        { Action::ModulationMatrix, "Modulation Matrix...", 0 },
        { Action::Declick, "Declick", 0 },
        { Action::BendRange2, "+- 2", CycleAudioOptions::bendRanges[0] },
        { Action::BendRange6, "+- 6", CycleAudioOptions::bendRanges[1] },
        { Action::BendRange12, "+- 12", CycleAudioOptions::bendRanges[2] }
    }};
    return result;
}

const Command& command(Action action) {
    return commands().at(static_cast<std::size_t>(action));
}

const Command* commandForMenuId(int menuId) {
    for (const auto& candidate : commands()) {
        if (static_cast<int>(candidate.action) == menuId) {
            return &candidate;
        }
    }
    return nullptr;
}

bool checked(Action action, const CycleAudioOptions::Facts& facts) {
    if (action == Action::Declick) {
        return facts.declick == 1;
    }
    const int range = command(action).bendRange;
    return range != 0 && facts.pitchBendRange == range;
}

const std::array<std::optional<Action>, 4>& rows() {
    static constexpr std::array<std::optional<Action>, 4> result {{
        Action::Declick, std::nullopt, Action::PitchBendRange, Action::ModulationMatrix
    }};
    return result;
}

const std::array<Action, 3>& ranges() {
    static constexpr std::array<Action, 3> result { Action::BendRange2, Action::BendRange6, Action::BendRange12 };
    return result;
}

}
