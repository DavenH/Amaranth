#include "TimeSurfaceStylePresentation.h"

namespace TimeSurfaceStyles {

const std::array<GroupInfo, 3>& groups() {
    static constexpr std::array<GroupInfo, 3> result {{
        { Group::Canonical, nullptr },
        { Group::Experimental, "Experimental" },
        { Group::Legacy, "Legacy" }
    }};
    return result;
}

const Entry* find(int index) {
    for (const auto& entry : entries) {
        if (static_cast<int>(entry.style) == index) {
            return &entry;
        }
    }
    return nullptr;
}

const Entry* find(const juce::String& id) {
    for (const auto& entry : entries) {
        if (id == entry.id) {
            return &entry;
        }
    }
    return nullptr;
}

const char* id(ScalarSurfaceTimeStyle style) {
    const auto* entry = find(static_cast<int>(style));
    return entry != nullptr ? entry->id : id(defaultStyle);
}

ScalarSurfaceTimeStyle fromId(const juce::String& id) {
    const auto* entry = find(id);
    return entry != nullptr ? entry->style : defaultStyle;
}

}
