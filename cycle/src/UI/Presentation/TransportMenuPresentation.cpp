#include "TransportMenuPresentation.h"

namespace TransportMenuPresentation {

const std::array<Command, 6>& commands() {
    static constexpr std::array<Command, 6> result {{
        { Action::TogglePlayback, "Toggle playback", "Start or stop playback.", title,
          { Key::Space, Key::Return }, 2 },
        { Action::Start, "Start", "Move transport to start.", title, { Key::Home, Key::None }, 1 },
        { Action::End, "End", "Move transport to end.", title, { Key::End, Key::None }, 1 },
        { Action::PreviousPreset, "Previous preset", "Select the previous preset.", "Navigation",
          { Key::Rewind, Key::None }, 1 },
        { Action::NextPreset, "Next preset", "Select the next preset.", "Navigation",
          { Key::FastForward, Key::None }, 1 },
        { Action::PresetBrowser, "Preset browser", "Show the preset browser.", "File", { Key::P, Key::None }, 1 }
    }};
    return result;
}

const Command& command(Action action) {
    return commands().at(static_cast<std::size_t>(action));
}

const std::array<std::optional<Action>, 8>& rows() {
    static constexpr std::array<std::optional<Action>, 8> result {{
        Action::TogglePlayback, std::nullopt, Action::Start, Action::End, std::nullopt,
        Action::PreviousPreset, Action::NextPreset, Action::PresetBrowser
    }};
    return result;
}

}
