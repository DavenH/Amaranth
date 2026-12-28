#pragma once

#include <array>

#include "JuceHeader.h"

// C1's dependency eligibility, independent of graph nodes and numerical preparation.
// Entries retain first-seen order so the legacy graph applies its original edges.
class GraphicRefreshPlan {
public:
    enum class Target { Time, Spectrum, Envelope, Scratch };

    GraphicRefreshPlan(const juce::Array<int>& meshTypes, int viewStage);
    // Literal C1 graph eligibility for EnvelopeDelegate -> EnvelopeProcessor.
    static bool envelopeStageEnabled(int viewStage);

    bool contains(Target target) const;
    void merge(const GraphicRefreshPlan& other);
    const Target* begin() const { return targets.data(); }
    const Target* end() const { return targets.data() + count; }

private:
    void add(Target target);

    std::array<Target, 4> targets {};
    int count {};
};
