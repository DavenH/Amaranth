#include "SelectionCursorPresentation.h"

namespace SelectionCursorPresentation {

std::optional<Kind> handle(int highlightedEdge) {
    if (highlightedEdge < 0) {
        return {};
    }
    if (highlightedEdge == 5) {
        return Kind::DraggingHand;
    }
    if (highlightedEdge == 4) {
        return Kind::Move;
    }
    return highlightedEdge % 2 == 0 ? Kind::HResize : Kind::VResize;
}

Kind selector(const Facts& facts) {
    if (facts.boxing) {
        return facts.shift ? (facts.command ? Kind::BoxSubtract : Kind::BoxAdd) : Kind::Cross;
    }
    return facts.withinReshape ? Kind::VResize : Kind::Cross;
}

Kind resolve(const Facts& facts) {
    if (const auto cursor = handle(facts.highlightedEdge)) {
        return *cursor;
    }
    return authoringTool(facts.surface, facts.pencil, facts.axe, facts.rightButtonDown).value_or(selector(facts));
}

Kind pencil(bool rightButtonDown) {
    return rightButtonDown ? Kind::PencilEdit : Kind::Pencil;
}

std::optional<Kind> authoringTool(bool surface, bool pencilTool, bool axe, bool rightButtonDown) {
    if (!pencilTool && !axe) {
        return std::nullopt;
    }
    if (surface != axe) {
        return Kind::NotApplicable;
    }
    return pencilTool ? pencil(rightButtonDown) : Kind::Hidden;
}

std::optional<Sprite> sprite(Kind kind) {
    switch (kind) {
        case Kind::Cross:       return Sprite { { 0, 48, 24, 24 }, { 11, 11 } };
        case Kind::BoxAdd:      return Sprite { { 120, 144, 24, 24 }, { 11, 11 } };
        case Kind::BoxSubtract: return Sprite { { 96, 144, 24, 24 }, { 11, 11 } };
        case Kind::Pencil:      return Sprite { { 24, 48, 24, 24 }, {} };
        case Kind::PencilEdit:  return Sprite { { 48, 48, 24, 24 }, {} };
        case Kind::NotApplicable: return Sprite { { 192, 168, 24, 24 }, {} };
        default:               return {};
    }
}

}
