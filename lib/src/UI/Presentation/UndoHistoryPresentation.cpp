#include "UndoHistoryPresentation.h"

namespace UndoHistoryPresentation {

std::string pointList(PointListMutation::Kind kind, std::size_t affectedCount) {
    if (kind == PointListMutation::Kind::ReplaceRange) {
        return pencilDraw;
    }
    const int count = static_cast<int>(affectedCount);
    return std::string(kind == PointListMutation::Kind::Append ? "Add " : "Remove ")
            + std::to_string(count) + (count == 1 ? " vertex" : " vertices");
}

std::string vertexChange(std::ptrdiff_t difference, std::size_t selectedCount) {
    const auto count = difference != 0
            ? static_cast<std::size_t>(difference > 0 ? difference : -difference) : selectedCount;
    const auto* action = difference > 0 ? "Add " : difference < 0 ? "Remove " : "Transform ";
    return std::string(action) + std::to_string(count) + (count == 1 ? " vertex" : " vertices");
}

const char* line(bool removal) {
    return removal ? "Line deletion" : "Line addition";
}

const char* cubeChange(std::size_t beforeCount, std::size_t afterCount) {
    // Original cube actions call an unchanged count a deletion too.
    return line(beforeCount >= afterCount);
}

}
