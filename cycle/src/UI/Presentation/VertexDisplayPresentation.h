#pragma once

#include <array>

#include <Util/CommonEnums.h>

namespace VertexDisplayPresentation {

inline constexpr const char* label = "Draw verts only on hover";
inline constexpr const char* scalesLabel = "Draw scales and tags";
inline constexpr int scalesMenuId = 8;
inline constexpr const char* pointSizeTitle = "Vertex Point Size";

struct PointSizeEntry {
    int menuId;
    int scale;
    const char* label;
};

inline constexpr std::array<PointSizeEntry, 3> pointSizeEntries {{
    { 16, ScaleSizes::ScaleSmall, "1x" },
    { 17, ScaleSizes::ScaleMed, "2x" },
    { 18, ScaleSizes::ScaleLarge, "4x" }
}};

constexpr const PointSizeEntry* pointSizeForMenuId(int menuId) {
    for (const auto& entry : pointSizeEntries) {
        if (entry.menuId == menuId) {
            return &entry;
        }
    }
    return nullptr;
}

}
