#include <algorithm>

#include "PointListInteraction.h"
#include "../Curve/Mesh/Vertex.h"
#include "../Util/NumberUtils.h"

namespace PointListInteraction {

bool selectsDraggedCurrent(bool creating, bool selectorEligible, bool selectionButtonDown) {
    return creating || (selectorEligible && selectionButtonDown);
}

bool resetsSelectionBeforeMembership(PointListMutation::Kind kind, bool forward) {
    return kind != PointListMutation::Kind::Append || !forward;
}

SelectorAction selectorAction(const SelectorFacts& facts) {
    if (facts.left) {
        if (facts.modifiers.shift && (facts.selectWithRight || facts.shiftLeftBoxSelection)) {
            return SelectorAction::BoxSelect;
        }
        if (facts.highlightedCorner) {
            return SelectorAction::DragCorner;
        }
        if (facts.modifiers.command || (facts.withinReshape && !facts.vertexHit)) {
            return SelectorAction::Reshape;
        }
        return facts.selectWithRight ? SelectorAction::Create : SelectorAction::Select;
    }
    if (facts.right) {
        if (facts.modifiers.shift && !facts.selectWithRight) {
            return SelectorAction::BoxSelect;
        }
        if (facts.inSelection && !facts.modifiers.shift) {
            return SelectorAction::ClearSelection;
        }
        if (facts.modifiers.command) {
            return SelectorAction::SelectConnected;
        }
        return facts.selectWithRight ? SelectorAction::Select : SelectorAction::Create;
    }
    return facts.middle ? SelectorAction::MiddleZoom : SelectorAction::Idle;
}

bool selectionButton(bool left, bool right, bool selectWithRight) {
    return selectWithRight ? right : left;
}

Selection selection(const std::vector<Vertex*>& selected, Vertex* current, Vertex* fallback, bool shift) {
    auto* vertex = current != nullptr ? current : fallback;
    if (vertex == nullptr) {
        return {};
    }
    if (shift) {
        return { std::find(selected.begin(), selected.end(), vertex) != selected.end()
                ? SelectionDisposition::Remove : SelectionDisposition::Add, vertex };
    }
    return { std::find(selected.begin(), selected.end(), current) == selected.end()
            ? SelectionDisposition::Replace : SelectionDisposition::Keep, vertex };
}

bool applySelection(std::vector<Vertex*>& selected, const Selection& edit) {
    switch (edit.disposition) {
        case SelectionDisposition::Replace:
            selected.clear();
            selected.push_back(edit.vertex);
            return true;
        case SelectionDisposition::Add:
            selected.push_back(edit.vertex);
            return true;
        case SelectionDisposition::Remove: {
            const auto found = std::find(selected.begin(), selected.end(), edit.vertex);
            if (found == selected.end()) {
                return false;
            }
            selected.erase(found);
            return true;
        }
        case SelectionDisposition::None:
        case SelectionDisposition::Keep:
            return false;
    }
    return false;
}

Effects effects(Phase phase, const PhaseFacts& facts) {
    if (phase == Phase::History) {
        return { false, false, false, facts.historyApplied };
    }
    const bool reduce = phase == Phase::Movement && facts.loweredDetail && facts.firstMove
            && facts.realtime && facts.globalEligible;
    const bool restore = phase == Phase::Release && facts.candidateChanged && facts.globalEligible;
    const bool refresh = restore || (facts.candidateChanged && facts.globalEligible
            && facts.refreshEligible && facts.realtime);
    return { facts.candidateChanged, reduce, restore, refresh };
}

Drag drag(const Vertex2& previous, const Vertex2& current, Modifiers modifiers, std::size_t selectedCount) {
    Vertex2 diff = current - previous;
    if (modifiers.command) {
        diff.x = 0;
    } else if (modifiers.shift) {
        diff.y = 0;
    }
    return { diff, diff.isntNull() && selectedCount != 0 };
}

Vertex2 snap(Vertex2 position, Grid grid) {
    const int sizeX = NumberUtils::nextPower2(juce::roundToInt(0.7 * grid.minorX));
    const int sizeY = NumberUtils::nextPower2(juce::roundToInt(0.7 * grid.minorY));
    position.x *= sizeX;
    position.y *= sizeY;
    position.x = float(juce::roundToInt(position.x));
    position.y = float(juce::roundToInt(position.y));
    position.x /= sizeX;
    position.y /= sizeY;
    return position;
}

Motion motion(const Vertex2& before, const MotionFacts& facts) {
    Vertex2 candidate = before + facts.diff;
    Vertex2 clamped(candidate);
    if (facts.snap && facts.selectedCount == 1 && facts.origin != nullptr) {
        Vertex2 mouseDelta = facts.pointer - facts.start;
        if (facts.modifiers.command) {
            mouseDelta.x = 0;
        } else if (facts.modifiers.shift) {
            mouseDelta.y = 0;
        }
        clamped = snap(*facts.origin + mouseDelta, facts.grid);
        candidate = clamped;
    }
    NumberUtils::constrain(clamped.x, facts.xLimits);
    NumberUtils::constrain(clamped.y, facts.yLimits);
    return { before, candidate, clamped, clamped - before, candidate != before };
}

std::optional<Translation> translation(const Vertex& vertex, int xDimension, int yDimension,
        const Vertex2& diff, juce::Range<float> xLimits, juce::Range<float> yLimits) {
    const auto x = VertexValueEdit::prepareOffset(vertex, xDimension, diff.x, xLimits);
    const auto y = VertexValueEdit::prepareOffset(vertex, yDimension, diff.y, yLimits);
    if (!x.has_value() || !y.has_value()) {
        return std::nullopt;
    }
    return Translation { *x, *y };
}

}
