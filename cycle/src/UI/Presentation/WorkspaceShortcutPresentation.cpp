#include "WorkspaceShortcutPresentation.h"

namespace WorkspaceShortcutPresentation {

const std::array<Command, 5>& commands() {
    static constexpr std::array<Command, 5> result {{
        { Action::ToggleSpectrumDomain, "Toggle magnitude draw", "Toggle magnitude drawing mode.", "Graphics",
                { 'h', '/' }, 2, 0 },
        { Action::ShowEffects, "Filter tab", "Show the filter tab.", "View",
                { 'f', 0 }, 1, juce::ModifierKeys::commandModifier },
        { Action::ShowWaveform, "Resynthesis tab", "Show the resynthesis tab.", "View",
                { 'r', 0 }, 1, juce::ModifierKeys::commandModifier },
        { Action::SetAdditiveMode, "Additive mode", "Set additive spectrum mode.", "Spectrum",
                { '+', 0 }, 1, 0 },
        { Action::SetFilterMode, "Filter mode", "Set filter spectrum mode.", "Spectrum",
                { '-', 0 }, 1, 0 }
    }};
    return result;
}

const Command& command(Action action) {
    return commands().at(static_cast<std::size_t>(action));
}

const Command* shortcut(const juce::KeyPress& key) {
    for (const auto& candidate : commands()) {
        for (int index = 0; index < candidate.keyCount; ++index) {
            if (key == juce::KeyPress(candidate.keys[std::size_t(index)],
                    juce::ModifierKeys(candidate.modifiers), 0)) {
                return &candidate;
            }
        }
    }
    return nullptr;
}

}
