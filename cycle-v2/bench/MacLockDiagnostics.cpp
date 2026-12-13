#include <pthread.h>

#include "RealtimeDiagnostics.h"

// dyld interposes calls from other images only. Keep this in a separate dylib.
namespace {
thread_local CycleV2::RealtimeOperations* measured {};
}

void setLockDiagnostics(CycleV2::RealtimeOperations* operations) {
    measured = operations;
}

extern "C" int countedPthreadMutexLock(pthread_mutex_t* mutex) {
    if (measured != nullptr) {
        ++measured->locks;
    }
    return pthread_mutex_lock(mutex);
}

extern "C" int countedConditionWait(pthread_cond_t* condition, pthread_mutex_t* mutex) {
    if (measured != nullptr) {
        ++measured->waits;
    }
    return pthread_cond_wait(condition, mutex);
}

__attribute__((used)) static const struct {
    const void* replacement;
    const void* replacee;
} interpositions[] __attribute__((section("__DATA,__interpose"))) = {
    { (const void*) countedPthreadMutexLock, (const void*) pthread_mutex_lock },
    { (const void*) countedConditionWait, (const void*) pthread_cond_wait }
};
