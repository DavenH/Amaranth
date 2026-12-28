#include "MeshClickSelection.h"

#include "PointListInteraction.h"

namespace MeshClickSelection {

bool toggle(State state, Vertex* vertex, const Hooks& hooks) {
    const auto edit = PointListInteraction::selection(state.selected, vertex, nullptr, true);
    if (!PointListInteraction::applySelection(state.selected, edit)) {
        return false;
    }
    if (edit.disposition == PointListInteraction::SelectionDisposition::Add) {
        state.current = vertex;
    }
    if (hooks.repaint) {
        hooks.repaint();
    }
    if (hooks.refreshBounds) {
        hooks.refreshBounds();
    }
    if (hooks.prepareSelectedFrames) {
        hooks.prepareSelectedFrames();
    }
    return true;
}

std::optional<bool> apply(State state, bool shift, const Hooks& hooks) {
    auto* vertex = state.current;
    if (vertex == nullptr && hooks.fallback) {
        vertex = hooks.fallback();
    }
    if (vertex == nullptr) {
        return false;
    }
    const bool changed = shift ? toggle(state, vertex, hooks)
            : PointListInteraction::applySelection(state.selected,
                    PointListInteraction::selection(state.selected, state.current, vertex, false));
    if (!state.hiddenDimensions && state.current == nullptr) {
        state.current = vertex;
    }
    if (hooks.prepareFramesAndNotify && !hooks.prepareFramesAndNotify()) {
        return std::nullopt;
    }
    if (hooks.updateOpposite) {
        hooks.updateOpposite();
    }
    return changed;
}

}
