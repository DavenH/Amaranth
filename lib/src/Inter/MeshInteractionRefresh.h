#pragma once

#include <functional>

// Original Interactor refresh ordering. The caller retains storage, virtual
// source policy and event transport; the shared sequence owns their ordering.
namespace MeshInteractionRefresh {

struct State {
    bool& changed;
    bool& loweredDetail;
    bool& simpleRepaint;
};

struct Hooks {
    // These steps may notify foreign observers. True certifies that borrowed
    // state remains current; false stops before any further state access.
    std::function<bool()> prepareRaw;
    std::function<bool()> updateLocal;
    std::function<bool()> queueUpdate;
    std::function<bool()> updateOpposite;
    std::function<bool()> repaint;

    // Quiet source queries. Post-update eligibility is queried after raw/local
    // work; the extra condition is queried only for an active realtime source.
    std::function<bool()> warrantsGlobalUpdate;
    std::function<bool()> isCurrentActive;
    std::function<bool()> realtime;
    std::function<bool()> extraUpdateCondition;
};

// C1 consumes a prepared global change except while detail remains lowered.
// Local-only preparation preserves the caller's current change flag.
bool remainingChangeAfterRefresh(bool changed, bool loweredDetail, bool globalUpdate);
bool postUpdate(const Hooks& hooks);
bool refresh(State state, const Hooks& hooks);

}
