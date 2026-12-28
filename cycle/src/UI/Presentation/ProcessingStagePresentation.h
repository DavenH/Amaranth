#pragma once

#include <array>

#include <Util/CycleEnums.h>

namespace ProcessingStagePresentation {

inline constexpr const char* title = "Displayed Processing Stage";

struct Entry {
    int stage;
    int menuId;
    const char* label;
};

inline constexpr std::array<Entry, 4> entries {{
    { ViewStages::PreProcessing, 9, "1. Just wireframe" },
    { ViewStages::PostEnvelopes, 10, "2. After envelopes" },
    { ViewStages::PostSpectrum, 11, "3. After spectral filtering" },
    { ViewStages::PostFX, 12, "4. After effects" }
}};

constexpr const Entry* find(int stage) {
    for (const auto& entry : entries) {
        if (entry.stage == stage) {
            return &entry;
        }
    }
    return nullptr;
}

constexpr const Entry* forMenuId(int menuId) {
    for (const auto& entry : entries) {
        if (entry.menuId == menuId) {
            return &entry;
        }
    }
    return nullptr;
}

constexpr bool enabled(int stage, int rawDrawWave) {
    return find(stage) != nullptr && (stage != ViewStages::PreProcessing || rawDrawWave == 0);
}

}
