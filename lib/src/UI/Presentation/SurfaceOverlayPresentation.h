#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "LinePathPreparation.h"
#include "PointOverlayPresentation.h"
#include "ViewportGeometry.h"
#include "../../Array/ScopedAlloc.h"
#include "../../Curve/Mesh/SimpleIcpt.h"

namespace SurfaceOverlayPresentation {

struct Context {
    LinePathPreparation::Context path;
    int primaryDimension { Vertex::Time };
};

using ScratchWork = std::function<bool(Buffer<float>)>;
using WithScratch = std::function<bool(const ScratchWork&)>;

struct Resources {
    LinePathPreparation::GuideTables guide;
    // Invoke work once, immediately, inside the host's existing resource scope.
    // An empty borrowed buffer still invokes work; neither callback may escape.
    WithScratch withScratch;
};

struct Line {
    std::size_t firstPairIndex {};
    Vertex2 first;
    Vertex2 last;
    // Empty means the original ordinary line; otherwise an owning world strip.
    PointOverlayPresentation::Points path;
};

struct TagRef {
    std::size_t firstPairIndex {};
    int dimension {};
    int channel {};
};

// Only numeric data survives preparation. All pair points remain visible even
// when admission excludes their parent's line or tags, matching Panel3D.
struct Prepared {
    PointOverlayPresentation::Points intercepts;
    std::vector<Line> lines;
    std::vector<TagRef> tags;
};

class Builder final {
public:
    struct Counts {
        std::size_t preparations {};
        std::size_t tagPreparations {};
        std::size_t copiedInterceptPoints {};
        std::size_t lineVisits {};
        std::size_t deformedLines {};
        std::size_t producedPathPoints {};
        std::size_t copiedPathPoints {};
        std::size_t tagDimensionVisits {};
    };

    Prepared prepare(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                     bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted = {});
    Prepared prepareLines(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                          bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted = {});
    // Tag-only C1 pass: no path selection/preparation or Guide/Scratch borrowing.
    Prepared prepareTags(const std::vector<SimpleIcpt>& pairs,
                         const std::function<bool(VertCube*)>& cubeAdmitted = {});
    const Counts& counts() const { return work; }

private:
    Prepared copyPairs(const std::vector<SimpleIcpt>& pairs);
    Prepared preparePairs(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                          bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted, bool includeTags);
    bool preparePath(Line& line, VertCube* cube, const Context& context, const Resources& resources, bool haveSpeed);
    void appendTags(Prepared& prepared, std::size_t pairIndex, const VertCube* cube);

    ScopedAlloc<float> x;
    ScopedAlloc<float> y;
    ScopedAlloc<float> ramp;
    Counts work;
};

enum class Primitive { Line, Strip };
enum class Smoothing { Keep, Enable, Disable };

struct Stroke {
    Primitive primitive { Primitive::Line };
    PointOverlayPresentation::Points positions;
    Color colour;
    bool setColourBefore { true };
    Smoothing smoothingBefore { Smoothing::Keep };
    std::optional<float> widthBefore;
    // Applied after drawing and before widthAfter, preserving the original
    // connector colour visible to subsequent width/smoothing state changes.
    std::optional<Color> colourAfter;
    std::optional<float> widthAfter;
    // Preserve original C1 connector drawLine(..., true) submission as well as
    // the shared scalar projection consumed by Qt. Dense strips are not copied.
    std::optional<std::array<Vertex2, 2>> originalWorldLine;
};

struct Tag {
    int dimension {};
    int channel {};
    juce::Rectangle<float> source;
    juce::Rectangle<float> bounds;
    Color colour;
};

struct Frame {
    std::vector<Stroke> strokes;
    std::vector<Tag> tags;
};

using CurrentPair = std::function<bool(std::size_t firstPairIndex)>;
using TagMetrics = std::vector<juce::Rectangle<float>>;

std::array<Color, Vertex::numElements> tagColours();

// Quiet current-pair queries are borrowed only through this call. Navigation
// reprojects prepared paths without visiting topology, Guide tables or Scratch.
// Empty overrides preserve inherited C1 width/smoothing rather than resetting it.
Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
              const CurrentPair& currentPair = {}, const TagMetrics& tagMetrics = {});
Frame projectLines(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
                   const CurrentPair& currentPair = {}, bool vertical = false);
Frame projectTags(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
                  const TagMetrics& tagMetrics, bool vertical = false);

}
