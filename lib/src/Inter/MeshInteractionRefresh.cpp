#include "MeshInteractionRefresh.h"

#include "PointListInteraction.h"

namespace MeshInteractionRefresh {
namespace {

bool run(const std::function<bool()>& step) {
    return !step || step();
}

bool prepare(const Hooks& hooks) {
    return run(hooks.prepareRaw) && run(hooks.updateLocal);
}

}

bool remainingChangeAfterRefresh(bool changed, bool loweredDetail, bool globalUpdate) {
    return globalUpdate ? loweredDetail : changed;
}

bool postUpdate(const Hooks& hooks) {
    if (!prepare(hooks)) {
        return false;
    }
    const bool active = hooks.isCurrentActive && hooks.isCurrentActive();
    const bool realtime = hooks.realtime && hooks.realtime();
    const bool eligible = active && realtime
            && (!hooks.extraUpdateCondition || hooks.extraUpdateCondition());
    const auto effects = PointListInteraction::effects(PointListInteraction::Phase::Movement,
            { true, false, false, realtime, true, eligible, false });
    return !effects.globalRefresh || run(hooks.queueUpdate);
}

bool refresh(State state, const Hooks& hooks) {
    if (state.changed) {
        const bool globalUpdate = hooks.warrantsGlobalUpdate && hooks.warrantsGlobalUpdate();
        if (globalUpdate) {
            if (!postUpdate(hooks)) {
                return false;
            }
        } else if (!prepare(hooks) || !run(hooks.updateOpposite)) {
            return false;
        }
        state.changed = remainingChangeAfterRefresh(state.changed, state.loweredDetail, globalUpdate);
    } else if (state.simpleRepaint) {
        if (!run(hooks.repaint)) {
            return false;
        }
        state.simpleRepaint = false;
    }
    return true;
}

}
