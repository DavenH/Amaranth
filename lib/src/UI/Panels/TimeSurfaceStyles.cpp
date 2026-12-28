#include "TimeSurfaceStyles.h"

juce::PopupMenu TimeSurfaceStyles::menu(
        std::optional<ScalarSurfaceTimeStyle> selected,
        int firstItemId,
        int defaultItemId,
        const char* defaultLabel) {
    juce::PopupMenu canonical;
    juce::PopupMenu experimental;
    juce::PopupMenu legacy;
    if (defaultLabel != nullptr) {
        canonical.addItem(defaultItemId, defaultLabel, true, !selected.has_value());
        canonical.addSeparator();
    }
    for (const auto& entry : entries) {
        auto& target = entry.group == Group::Canonical ? canonical
                : entry.group == Group::Experimental ? experimental : legacy;
        target.addItem(firstItemId + (int) entry.style, entry.label, true, selected == entry.style);
    }
    canonical.addSeparator();
    for (const auto& group : groups()) {
        if (group.label != nullptr) {
            canonical.addSubMenu(group.label, group.group == Group::Experimental ? experimental : legacy);
        }
    }
    return canonical;
}
