#pragma once

#include <atomic>
#include <cstddef>

namespace TestSupport {
    // The sole global new/delete replacements remain in TestVoiceRasterizer.cpp.
    // Counts ordinary C++ allocations, not direct malloc or over-aligned allocation.
    extern thread_local bool countAllocations;
    extern std::atomic<std::size_t> allocationCount;

    class ScopedAllocationCount {
    public:
        ScopedAllocationCount() {
            allocationCount = 0;
            countAllocations = true;
        }

        ~ScopedAllocationCount() {
            countAllocations = false;
        }

        ScopedAllocationCount(const ScopedAllocationCount&) = delete;
        ScopedAllocationCount& operator=(const ScopedAllocationCount&) = delete;

        std::size_t count() const { return allocationCount.load(); }
    };
}
