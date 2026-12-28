#pragma once

#include <optional>

#include "JuceHeader.h"

class Vertex;

struct VertexValueDelta {
    int dimension { -1 };
    float before {};
    float after {};

    bool changed() const { return before != after; }
    VertexValueDelta inverse() const;
};

class VertexValueEdit final {
public:
    static std::optional<VertexValueDelta> prepareAbsolute(
            const Vertex& vertex,
            int dimension,
            float requested,
            juce::Range<float> limits);
    static std::optional<VertexValueDelta> prepareOffset(
            const Vertex& vertex,
            int dimension,
            float offset,
            juce::Range<float> limits);
    // JUCE sliders supply double offsets; narrow only after adding to the stored value.
    static std::optional<VertexValueDelta> prepareOffset(
            const Vertex& vertex,
            int dimension,
            double offset,
            juce::Range<float> limits);
    static bool canApply(const Vertex& vertex, const VertexValueDelta& delta);
    static bool apply(Vertex& vertex, const VertexValueDelta& delta);
    static std::optional<VertexValueDelta> compose(
            const VertexValueDelta& accumulated,
            const VertexValueDelta& movement);
};
