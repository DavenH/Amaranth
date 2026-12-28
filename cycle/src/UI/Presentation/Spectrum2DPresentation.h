#pragma once

#include <functional>
#include <optional>
#include <variant>
#include <vector>

#include <Array/ScopedAlloc.h>
#include <UI/Presentation/CurvePresentation.h>

#include "CurveViewportPresentation.h"

namespace Spectrum2DPresentation {

inline constexpr const char* magnitudeTitle = "Magnitude Spectrum";
inline constexpr const char* phaseTitle = "Phase Spectrum";
inline constexpr int decibelScaleCount = 24;
inline constexpr int scaleAtlasWidth = 1024;
inline constexpr int scaleAtlasHeight = 16;

// Owning publication from the control-thread source. These are processed harmonic
// values, not the authored Spect/Phase curve. No repository or topology is retained.
struct Prepared {
    std::vector<float> column;
    std::vector<float> harmonicRamp;
    std::vector<float> currentHarmonicRamp;
    int selectedMidiKey { -1 };
    int currentMidiKey { -1 };
    bool magnitude { true };
    int phaseScale {};
    float amplitudeTension { 500.f };
    juce::Range<float> frequencyLimits { 0.f, 1.f };
};

struct State {
    bool mouseOver {};
    int closestHarmonic { -1 };
    int pointSizeScale { 1 };

    bool operator==(const State& other) const {
        return mouseOver == other.mouseOver && closestHarmonic == other.closestHarmonic
                && pointSizeScale == other.pointSizeScale;
    }
};

CurveViewportPresentation viewport(float spectralMargin);
std::vector<float> decibelLevels(float amplitudeTension);

struct TextExtent {
    float advance {};
    float height {};
};
using MeasureText = std::function<TextExtent(const juce::String&)>;

struct Scale {
    juce::String text;
    juce::Rectangle<float> atlasBounds;
    juce::Point<float> inkBaseline;
};
struct ScaleAtlas {
    std::vector<Scale> scales;
    float brightness {};
};

// Toolkit measurement only. The original truncation, atlas gutters, strings and
// selected/current-key distinction remain here, not in either painter.
ScaleAtlas scaleAtlas(const Prepared& prepared, const State& state, const MeasureText& measure);

struct Fill {
    float x1 {};
    float y1 {};
    float x2 {};
    float y2 {};
    Color first;
    Color second;
};
struct Line {
    float x1 {};
    float y1 {};
    float x2 {};
    float y2 {};
    Color first;
    Color second;
};
struct LineStrip {
    std::vector<juce::Point<float>> points;
    Color colour;
};
using Command = std::variant<Fill, Line, LineStrip>;
using Drawing = std::vector<Command>;

struct Label {
    size_t scaleIndex {};
    juce::String text;
    juce::Rectangle<float> bounds;
    juce::Rectangle<float> clipBounds;
    juce::Rectangle<float> atlasBounds;
    juce::Point<float> inkBaseline;
    juce::Point<float> shadowBaseline;
    Color ink;
    Color shadow;
};

struct Work {
    size_t harmonicValuesProjected {};
    size_t columnValuesProjected {};
    size_t phaseValuesProjected {};
    size_t widthComparisons {};
};

struct Frame {
    ViewportGeometry::Bounds bounds { 0, 0 };
    Drawing background;
    Line threshold;
    Drawing beforeTail;
    // Original fillAndOutlineColoured(..., 0.15f, true, false), without outline.
    CurvePresentation::Product denseTail;
    std::vector<Line> afterTail;
    std::vector<Label> labels;
    Work work;
};

// Serialized control-thread projection. SIMD scratch is reused; the returned
// product owns every coordinate/colour/string. O(selected harmonics + emitted
// phase-grid values), independent of unrelated columns, meshes and audio data.
class Builder {
public:
    Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                  const ZoomRect& zoom, const ScaleAtlas& atlas, const State& state = {});

private:
    struct Bars {
        Buffer<float> x;
        Buffer<float> y;
        int start {};
        int end {};
        int one {};
        int three {};
        int six {};
        float base {};
    };

    void background(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                    const ZoomRect& zoom, Frame& frame);
    void magnitudeGrid(int harmonicCount, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom, Frame& frame);
    void phaseGrid(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                   const ZoomRect& zoom, Frame& frame);
    void partials(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                  const ZoomRect& zoom, const State& state, Frame& frame);
    std::optional<Bars> prepareBars(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                                   const ZoomRect& zoom, Work& work);
    void highlight(const State& state, const Bars& bars, float top, Drawing& drawing);
    void barFills(const Bars& bars, Frame& frame);
    void barOutlines(const Bars& bars, std::vector<Line>& drawing);
    void labels(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                const ZoomRect& zoom, const ScaleAtlas& atlas, const State& state, Frame& frame);

    ScopedAlloc<float> scaledRamp;
    ScopedAlloc<float> scaledColumn;
    ScopedAlloc<float> levels;
    ScopedAlloc<float> progress;
    ScopedAlloc<float> reducedRamp;
    ScopedAlloc<float> phaseLines;
    ScopedAlloc<float> phaseCopy;
    float levelTension { -1.f };
};

}
