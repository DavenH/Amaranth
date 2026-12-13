#include <catch2/catch_test_macros.hpp>
#include <new>
#if defined(__APPLE__)
#include <pthread.h>
#endif

#include "../bench/RealtimeDiagnostics.h"

TEST_CASE("Prepared processing diagnostics detect heap traffic and blocking calls",
        "[cycle-v2][audio][realtime-safety]") {
    CycleV2::RealtimeOperations result;
    {
        CycleV2::ScopedRealtimeDiagnostics diagnostics;
        auto* memory = ::operator new(10);
        ::operator delete(memory);
      #if defined(__APPLE__)
        pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
        pthread_mutex_lock(&mutex);
        pthread_mutex_unlock(&mutex);
        pthread_mutex_destroy(&mutex);
      #endif
        result = diagnostics.operations;
    }
    REQUIRE(result.allocations == 1);
    REQUIRE(result.deallocations == 1);
  #if defined(__APPLE__)
    REQUIRE(result.locks == 1);
  #endif
}
