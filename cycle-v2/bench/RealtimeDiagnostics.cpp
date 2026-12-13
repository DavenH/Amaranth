#include <cstdlib>
#include <new>

#include "RealtimeDiagnostics.h"

#if defined(__APPLE__)
void setLockDiagnostics(CycleV2::RealtimeOperations* operations);
#endif

namespace {
thread_local CycleV2::RealtimeOperations* measured {};
}

namespace CycleV2 {

ScopedRealtimeDiagnostics::ScopedRealtimeDiagnostics() :
        previous(measured) {
    measured = &operations;
  #if defined(__APPLE__)
    setLockDiagnostics(measured);
  #endif
}

ScopedRealtimeDiagnostics::~ScopedRealtimeDiagnostics() {
    measured = previous;
  #if defined(__APPLE__)
    setLockDiagnostics(measured);
  #endif
}

}

void* operator new(std::size_t size) {
    if (measured != nullptr) {
        ++measured->allocations;
    }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* memory) noexcept {
    if (measured != nullptr && memory != nullptr) {
        ++measured->deallocations;
    }
    std::free(memory);
}

void operator delete[](void* memory) noexcept { ::operator delete(memory); }
void operator delete(void* memory, std::size_t) noexcept { ::operator delete(memory); }
void operator delete[](void* memory, std::size_t) noexcept { ::operator delete(memory); }
