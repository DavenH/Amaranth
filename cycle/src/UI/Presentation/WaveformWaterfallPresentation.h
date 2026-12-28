#pragma once

#include <cstddef>
#include <vector>

#include <Array/Column.h>

#include "WaveformProcessedPresentation.h"

namespace WaveformWaterfallPresentation {

struct Trace {
    std::vector<float> x;
    std::vector<float> y;
    float alpha {};
};

struct Prepared {
    std::vector<Trace> traces;
};

struct State {
    bool drawWave {};
    bool mouseOver {};
};

struct Stroke {
    std::vector<juce::Point<float>> points;
    Color colour;
};

struct Frame {
    std::vector<Stroke> traces;
    float lineWidth { 1.f };
    bool smoothing { true };
};

struct Work {
    std::size_t tracesPrepared {};
    std::size_t preparedValues {};
    std::size_t projectedValues {};
};

// Serialized presentation scratch, borrowing the original processed interpolator.
// Preparation owns only selected world traces; navigation and hover only project.
class Builder {
public:
    explicit Builder(WaveformProcessedPresentation::Builder& interpolation);

    // Original defined grids keep their exact float stepping and column-x lookup.
    // Insufficient columns/depth or an unrepresentable float step produce nothing;
    // selected zero/nonfinite x intervals cannot interpolate and are skipped.
    Prepared prepare(const std::vector<Column>& columns, float progress, float depth);
    Frame project(const Prepared& prepared, const State& state,
                  const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);
    const Work& work() const { return counts; }

private:
    WaveformProcessedPresentation::Builder& interpolation;
    ScopedAlloc<float> sampleX;
    ScopedAlloc<float> sampleY;
    Work counts;
};

}
