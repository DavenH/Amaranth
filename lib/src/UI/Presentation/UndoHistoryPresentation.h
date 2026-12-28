#pragma once

#include <cstddef>
#include <string>

#include <Curve/Mesh/PointListMutation.h>

namespace UndoHistoryPresentation {

inline constexpr const char* sliderAdjustment = "Slider adjustment";
inline constexpr const char* transformVertices = "Transform Vertices";
inline constexpr const char* guideCurveAssignment = "Guide curve assignment";
inline constexpr const char* pencilDraw = "Pencil Draw";

std::string pointList(PointListMutation::Kind kind, std::size_t affectedCount);
std::string vertexChange(std::ptrdiff_t difference, std::size_t selectedCount);
const char* line(bool removal);
const char* cubeChange(std::size_t beforeCount, std::size_t afterCount);

}
