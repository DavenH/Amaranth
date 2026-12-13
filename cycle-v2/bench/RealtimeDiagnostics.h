#pragma once

#include <cstddef>

namespace CycleV2 {

// Link RealtimeDiagnostics.cpp once in test executables only.
struct RealtimeOperations {
    size_t allocations {};
    size_t deallocations {};
    size_t locks {};
    size_t waits {};
};

class ScopedRealtimeDiagnostics {
public:
    ScopedRealtimeDiagnostics();
    ~ScopedRealtimeDiagnostics();

    ScopedRealtimeDiagnostics(const ScopedRealtimeDiagnostics&) = delete;
    ScopedRealtimeDiagnostics& operator=(const ScopedRealtimeDiagnostics&) = delete;

    RealtimeOperations operations;
private:
    RealtimeOperations* previous;
};

}
