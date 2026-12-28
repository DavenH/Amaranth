#pragma once

#include <cstddef>
#include <vector>

#include <Array/ScopedAlloc.h>
#include <UI/Presentation/CurvePresentation.h>

namespace WaveformProcessedPresentation {

struct Selection {
    int first { -1 };
    int second { -1 };
    float portion {};
};

Selection select(float progress, std::size_t columnCount);

// Original panel facts. Hover, visibility and material changes only reproject;
// they never invalidate the selected numeric cross-section.
struct State {
    int viewStage {};
    std::size_t columnCount {};
    bool drawWave {};
    bool drawGrid {};
    bool meshEnabled {};
    bool waterfall {};
    bool mouseOver {};

    bool operator==(const State& other) const;
};

bool shouldDrawFill(const State& state);
bool shouldDrawOutline(const State& state);

// Owning world-space samples. fillAlpha is the original normalized shape;
// the panel's source opacity is applied only during projection.
struct Prepared {
    std::vector<float> x;
    std::vector<float> y;
    std::vector<float> fillAlpha;
};

struct Frame {
    CurvePresentation::Product fill;
    std::vector<juce::Point<float>> outline;
    Color outlineColour;
};

struct Work {
    std::size_t interpolatedValues {};
    std::size_t downsampledValues {};
    std::size_t preparedValues {};
    std::size_t projectedValues {};
};

// Serialized control-thread scratch. Preparation touches only the selected two
// columns; projection reads immutable samples and never consults a domain owner.
class Builder {
public:
    Prepared prepare(Buffer<float> first, Buffer<float> second, float portion);
    Frame project(const Prepared& prepared, const State& state,
                  const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

    // C1's waterfall borrows scratch until the next operation on this builder.
    // The same interpolation algorithm serves both original and native callers.
    BufferXY interpolate(Buffer<float> first, Buffer<float> second, float portion);
    const Work& work() const { return counts; }

private:
    CurvePresentation::Product projectFill(const Prepared& prepared, const State& state,
            const BufferXY& scaled, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);
    void projectOutline(const State& state, const BufferXY& scaled, Frame& frame);

    ScopedAlloc<float> sampleX;
    ScopedAlloc<float> sampleY;
    ScopedAlloc<float> alpha;
    ScopedAlloc<float> downsample;
    Work counts;
};

}
