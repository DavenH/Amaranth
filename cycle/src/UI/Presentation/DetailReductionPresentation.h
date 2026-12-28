#pragma once

#include <array>

namespace DetailReductionPresentation {

inline constexpr const char* title = "Detail Reduction";

struct Entry {
    int factor;
    int menuId;
    const char* label;
};

inline constexpr std::array<Entry, 3> entries {{
    { 1, 19, "1x" },
    { 3, 20, "3x" },
    { 5, 21, "5x" }
}};

constexpr const Entry* find(int factor) {
    for (const auto& entry : entries) {
        if (entry.factor == factor) {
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

}
