#include <mutex>

#include "Curve.h"
#include "CurveTableLease.h"

namespace {
    struct TableLifetime {
        std::mutex mutex;
        unsigned leases {};
        bool allocatedByLeases {};
    };

    TableLifetime& lifetime() {
        static TableLifetime state;
        return state;
    }
}

CurveTableLease::CurveTableLease() {
    auto& state = lifetime();
    const std::lock_guard<std::mutex> lock(state.mutex);
    if (state.leases == 0) {
        // An unleased caller may already own the table. Borrow, but never delete
        // that allocation; raw owners must not delete it while leases are active.
        state.allocatedByLeases = Curve::table == nullptr;
        Curve::calcTable();
    }
    ++state.leases;
}

CurveTableLease::~CurveTableLease() {
    auto& state = lifetime();
    const std::lock_guard<std::mutex> lock(state.mutex);
    if (--state.leases == 0 && state.allocatedByLeases) {
        Curve::deleteTable();
        state.allocatedByLeases = false;
    }
}
