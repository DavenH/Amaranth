#include <Util/CommonEnums.h>

#include "AuthoringToolPresentation.h"

namespace AuthoringToolPresentation {

const std::array<Command, 4>& commands() {
    static constexpr std::array<Command, 4> result {{
        { Action::Selector, "Select tool", "Use the selection tool.", "Tools", '4', Tools::Selector },
        { Action::Pencil, "Pencil tool", "Use the pencil tool.", "Tools", '5', Tools::Pencil },
        { Action::Axe, "Axe tool", "Use the axe tool.", "Tools", '6', Tools::Axe },
        { Action::Cycle, "Cycle tool", "Cycle through tools.", "Tools", 'l', -1 }
    }};
    return result;
}

const Command& command(Action action) {
    return commands().at(static_cast<std::size_t>(action));
}

const Command* shortcut(const juce::KeyPress& key) {
    for (const auto& candidate : commands()) {
        if (key == juce::KeyPress(candidate.key, {}, 0)) {
            return &candidate;
        }
    }
    return nullptr;
}

}
