#include "Runtime/NodePerformance.h"
#include "Graph/NodeGraph.h"

namespace CycleV2 {

void NodePerformanceSample::finish(size_t index, uint64_t key, NodeKind kind,
        std::chrono::steady_clock::time_point started) noexcept {
    const auto duration = std::chrono::steady_clock::now() - started;
    if (index >= steps.size()) {
        ++omittedCalls;
        return;
    }
    auto& step = steps[index];
    step.nodeKey = key;
    step.kind = static_cast<uint16_t>(kind);
    step.nanoseconds += (uint32_t) std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
    ++step.calls;
}

void NodePerformance::add(uint64_t graphRevision, const NodePerformanceSample& sample) {
    if (revision != graphRevision) {
        *this = {};
        revision = graphRevision;
    }
    if (!sample.enabled) {
        return;
    }
    ++blocks;
    omittedCalls += sample.omittedCalls;
    for (size_t index = 0; index < sample.steps.size(); ++index) {
        const auto& step = sample.steps[index];
        if (step.calls == 0) {
            continue;
        }
        if (totals.size() <= index) {
            totals.resize(index + 1);
        }
        auto& total = totals[index];
        total.kind = static_cast<NodeKind>(step.kind);
        total.nodeKey = step.nodeKey;
        total.calls += step.calls;
        total.nanoseconds += step.nanoseconds;
        nanoseconds += step.nanoseconds;
        recordPerformanceSample(total.activeBlocks, (step.nanoseconds + 999ULL) / 1000);
    }
}

juce::var NodePerformance::toVar() const {
    auto* report = new juce::DynamicObject();
    report->setProperty("graphRevision", (juce::int64) revision);
    report->setProperty("sampledBlocks", (juce::int64) blocks);
    report->setProperty("omittedCalls", (juce::int64) omittedCalls);
    juce::Array<juce::var> nodes;
    for (size_t index = 0; index < totals.size(); ++index) {
        const auto& total = totals[index];
        if (total.calls == 0) {
            continue;
        }
        auto* node = new juce::DynamicObject();
        node->setProperty("step", (int) index);
        node->setProperty("nodeKey", juce::String::toHexString((juce::int64) total.nodeKey));
        node->setProperty("kind", labelForNodeKind(total.kind));
        node->setProperty("callsPerBlock", (double) total.calls / blocks);
        node->setProperty("microsecondsPerBlock", total.nanoseconds / (1000.0 * blocks));
        node->setProperty("percentOfNodeTime", nanoseconds == 0 ? 0.0 : 100.0 * total.nanoseconds / nanoseconds);
        node->setProperty("activeBlockDuration", performanceDistributionToVar(total.activeBlocks));
        nodes.add(juce::var(node));
    }
    report->setProperty("nodes", nodes);
    return juce::var(report);
}

}
