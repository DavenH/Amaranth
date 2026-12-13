#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <vector>

#include "Runtime/PerformanceDistribution.h"

namespace CycleV2 {

enum class NodeKind;

struct NodePerformanceSample {
    struct Step {
        uint64_t nodeKey {};
        uint32_t nanoseconds {};
        uint16_t calls {};
        uint16_t kind {};
    };

    void finish(size_t index, uint64_t key, NodeKind kind,
            std::chrono::steady_clock::time_point started) noexcept;

    bool enabled {};
    uint32_t omittedCalls {};
    std::array<Step, 128> steps {};
};

class NodePerformance {
public:
    void add(uint64_t graphRevision, const NodePerformanceSample& sample);
    juce::var toVar() const;

private:
    struct Total {
        uint64_t nodeKey {};
        uint64_t calls {};
        uint64_t nanoseconds {};
        NodeKind kind {};
        PerformanceDistribution activeBlocks;
    };

    uint64_t revision {};
    uint64_t blocks {};
    uint64_t nanoseconds {};
    uint64_t omittedCalls {};
    std::vector<Total> totals;
};

}
