#include <utility>

#include "AsyncUIUpdateIntent.h"

void AsyncUIUpdateIntent::restore() {
    ++reductionLevel;
    refreshRequested = true;
}

AsyncUIUpdateIntent::Pending AsyncUIUpdateIntent::take(bool retainRefresh) {
    const int detail = std::exchange(reductionLevel, 0);
    const bool refresh = refreshRequested;
    if (!retainRefresh) {
        refreshRequested = false;
    }
    return { detail, refresh };
}

void AsyncUIUpdateIntent::clear() {
    reductionLevel = 0;
    refreshRequested = false;
}
