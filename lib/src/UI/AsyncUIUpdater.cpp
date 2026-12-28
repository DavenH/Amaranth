#include "AsyncUIUpdater.h"

using namespace juce;

AsyncUIUpdater::AsyncUIUpdater() :
        forceNextUIUpdate(false) {
}

void AsyncUIUpdater::doGlobalUIUpdate(bool force) {}

void AsyncUIUpdater::reduceDetail() {}

void AsyncUIUpdater::restoreDetail() {}

void AsyncUIUpdater::triggerReduceUpdate() {
    jassert(intent.level() == 0);
    intent.reduce();

    triggerAsyncUpdate();
}

void AsyncUIUpdater::triggerRestoreUpdate() {
    intent.restore();

    triggerAsyncUpdate();
}

void AsyncUIUpdater::triggerRefreshUpdate() {
    intent.refresh();

    triggerAsyncUpdate();
}

void AsyncUIUpdater::handleAsyncUpdate() {
    if (intent.level() < 0) {
        reduceDetail();
    } else if (intent.level() > 0) {
        restoreDetail();
    }

    intent.clearDetail();
    if (intent.refreshPending()) {
        doGlobalUIUpdate(forceNextUIUpdate);
    }

    forceNextUIUpdate = false;
}

bool AsyncUIUpdater::isDetailReduced() const {
    return intent.restorationPending();
}
