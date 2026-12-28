#include <cmath>
#include <limits>
#include <utility>

#include "SurfaceOverlayPresentation.h"
#include "../../Util/Geometry.h"

namespace SurfaceOverlayPresentation {
namespace {

const Color shadow(0.1f, 0.1f, 0.3f, 0.6f);
const Color ink(0.7f, 0.7f, 1.f, 0.8f);
const Color connector(0.7f, 0.7f, 0.7f, 0.5f);

bool admitted(VertCube* cube, const std::function<bool(VertCube*)>& check) {
    return cube == nullptr || !check || check(cube);
}

Vertex2 displayPoint(Vertex2 point, bool vertical) {
    return vertical ? Vertex2(point.y, point.x) : point;
}

Vertex2 projectPoint(const Vertex2& point, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    return { ViewportGeometry::scaleX(point.x, bounds, zoom), ViewportGeometry::scaleY(point.y, bounds, zoom) };
}

Stroke& appendLine(Frame& frame, const Vertex2& first, const Vertex2& last, const Color& colour) {
    frame.strokes.emplace_back();
    auto& stroke = frame.strokes.back();
    stroke.colour = colour;
    stroke.positions.resize(2);
    stroke.positions.x[0] = first.x;
    stroke.positions.y[0] = first.y;
    stroke.positions.x[1] = last.x;
    stroke.positions.y[1] = last.y;
    return stroke;
}

void appendConnector(Frame& frame, const Vertex2& first, const Vertex2& last,
                     const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom, bool disableSmoothing) {
    auto& stroke = appendLine(frame, projectPoint(first, bounds, zoom), projectPoint(last, bounds, zoom), connector);
    stroke.setColourBefore = false;
    stroke.originalWorldLine = std::array<Vertex2, 2> { first, last };
    if (disableSmoothing) {
        stroke.smoothingBefore = Smoothing::Disable;
    }
}

void projectOrdinary(Frame& frame, const Line& line, const ViewportGeometry::Bounds& bounds,
                     const ZoomRect& zoom, bool current, bool vertical) {
    const auto first = projectPoint(displayPoint(line.first, vertical), bounds, zoom);
    const auto last = projectPoint(displayPoint(line.last, vertical), bounds, zoom);
    auto& dark = appendLine(frame, { first.x, first.y + 0.5f }, { last.x, last.y + 0.5f }, shadow);
    dark.smoothingBefore = Smoothing::Enable;
    if (current) {
        dark.widthBefore = 2.f;
    }
    auto& bright = appendLine(frame, first, last, ink);
    if (current) {
        bright.widthAfter = 1.f;
    }
}

void projectDeformed(Frame& frame, const Line& line, const ViewportGeometry::Bounds& bounds,
                     const ZoomRect& zoom, bool current, bool vertical) {
    frame.strokes.emplace_back();
    auto& dark = frame.strokes.back();
    dark.primitive = Primitive::Strip;
    dark.colour = shadow;
    dark.smoothingBefore = Smoothing::Enable;
    dark.positions = line.path;
    if (vertical) {
        std::swap(dark.positions.x, dark.positions.y);
    }
    auto positions = dark.positions.buffers();
    ViewportGeometry::scaleX(positions.x, bounds, zoom);
    ViewportGeometry::scaleY(positions.y, bounds, zoom);
    if (current) {
        dark.widthBefore = 2.f;
    }
    Stroke bright;
    bright.primitive = Primitive::Strip;
    bright.colour = ink;
    bright.colourAfter = connector;
    bright.positions = dark.positions;
    auto offset = bright.positions.buffers();
    offset.x.add(0.5f);
    offset.y.add(0.5f);
    if (current) {
        bright.widthAfter = 1.f;
    }
    frame.strokes.push_back(std::move(bright));
    const Vertex2 first(line.path.x.front(), line.path.y.front());
    Vertex2 last(line.path.x.back(), line.path.y.back());
    auto second = line.last;
    last.x *= 0.9999f;
    second.x *= 0.9999f;
    appendConnector(frame, displayPoint(line.first, vertical), displayPoint(first, vertical), bounds, zoom, true);
    appendConnector(frame, displayPoint(last, vertical), displayPoint(second, vertical), bounds, zoom, false);
}

void appendProjectedTags(Frame& frame, const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                         const ZoomRect& zoom, const TagMetrics& metrics, bool vertical) {
    if (metrics.empty()) {
        return;
    }
    const auto colours = tagColours();
    std::size_t previous = std::numeric_limits<std::size_t>::max();
    Vertex2 anchor;
    int cumulativeWidth = 0;
    int count = 0;
    frame.tags.reserve(prepared.tags.size());
    for (const auto& reference : prepared.tags) {
        if (reference.firstPairIndex != previous) {
            const auto index = reference.firstPairIndex;
            auto first = projectPoint(
                    displayPoint({ prepared.intercepts.x[index], prepared.intercepts.y[index] }, vertical), bounds, zoom);
            auto second = projectPoint(
                    displayPoint({ prepared.intercepts.x[index + 1], prepared.intercepts.y[index + 1] }, vertical), bounds, zoom);
            anchor = Geometry::getSpacedVertex(-6, second, first);
            previous = index;
            cumulativeWidth = 0;
            count = 0;
        }
        if (!juce::isPositiveAndBelow(reference.channel, static_cast<int>(metrics.size()))) {
            continue;
        }
        const auto source = metrics[static_cast<std::size_t>(reference.channel)];
        const float x = anchor.x + cumulativeWidth - 2;
        const float y = juce::jmin(bounds.height - 16.f, anchor.y + 2.f + (count & 1 ? 1 : 0));
        frame.tags.push_back({ reference.dimension, reference.channel, source,
                { roundf(x), roundf(y), source.getWidth(), source.getHeight() },
                colours[static_cast<std::size_t>(reference.dimension)] });
        cumulativeWidth += source.getWidth();
        ++count;
    }
}

}

std::array<Color, Vertex::numElements> tagColours() {
    return { Color(0.6f, 0.6f, 0.6f), Color(0.65f, 0.6f, 0.4f), Color(0.65f, 0.7f, 0.4f),
             Color(0.6f, 0.3f, 0.3f), Color(0.3f, 0.4f, 0.65f), Color(0.7f, 0.5f, 0.8f) };
}

bool Builder::preparePath(Line& line, VertCube* cube, const Context& context,
                          const Resources& resources, bool haveSpeed) {
    const auto plan = LinePathPreparation::select(context.path,
            { line.first, line.last, cube, context.primaryDimension, haveSpeed }, resources.guide);
    if (!plan) {
        return false;
    }
    x.ensureSize(LinePathPreparation::resolution);
    y.ensureSize(LinePathPreparation::resolution);
    ramp.ensureSize(LinePathPreparation::resolution);
    BufferXY output { x.withSize(LinePathPreparation::resolution), y.withSize(LinePathPreparation::resolution) };
    const auto prepare = [&](Buffer<float> scratch) {
        return LinePathPreparation::prepareInto(output, ramp.withSize(LinePathPreparation::resolution),
                *plan, { resources.guide, scratch });
    };
    const bool produced = plan->needsScratch() && resources.withScratch
            ? resources.withScratch(prepare) : prepare({});
    if (!produced) {
        return false;
    }
    line.path.resize(LinePathPreparation::resolution);
    auto owned = line.path.buffers();
    output.x.copyTo(owned.x);
    output.y.copyTo(owned.y);
    ++work.deformedLines;
    work.producedPathPoints += line.path.size();
    work.copiedPathPoints += line.path.size();
    return true;
}

void Builder::appendTags(Prepared& prepared, std::size_t pairIndex, const VertCube* cube) {
    if (cube == nullptr || !cube->isDeformed()) {
        return;
    }
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        ++work.tagDimensionVisits;
        const int channel = cube->guideCurveAt(dimension);
        if (channel >= 0) {
            prepared.tags.push_back({ pairIndex, dimension, channel });
        }
    }
}

Prepared Builder::copyPairs(const std::vector<SimpleIcpt>& pairs) {
    work.copiedInterceptPoints += pairs.size();
    Prepared prepared;
    PointOverlayPresentation::copyIntercepts(prepared.intercepts, pairs);
    prepared.tags.reserve(pairs.size() * 3);
    return prepared;
}

Prepared Builder::prepare(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                          bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted) {
    return preparePairs(pairs, context, resources, haveSpeed, cubeAdmitted, true);
}

Prepared Builder::prepareLines(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                               bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted) {
    return preparePairs(pairs, context, resources, haveSpeed, cubeAdmitted, false);
}

Prepared Builder::preparePairs(const std::vector<SimpleIcpt>& pairs, const Context& context, const Resources& resources,
                               bool haveSpeed, const std::function<bool(VertCube*)>& cubeAdmitted, bool includeTags) {
    ++work.preparations;
    auto prepared = copyPairs(pairs);
    prepared.lines.reserve(pairs.size() / 2);
    for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
        ++work.lineVisits;
        auto* cube = pairs[index].parent;
        if (!admitted(cube, cubeAdmitted)) {
            continue;
        }
        prepared.lines.push_back({ index, Vertex2(pairs[index]), Vertex2(pairs[index + 1]), {} });
        preparePath(prepared.lines.back(), cube, context, resources, haveSpeed);
        if (includeTags) {
            appendTags(prepared, index, cube);
        }
    }
    return prepared;
}

Prepared Builder::prepareTags(const std::vector<SimpleIcpt>& pairs,
                              const std::function<bool(VertCube*)>& cubeAdmitted) {
    ++work.tagPreparations;
    auto prepared = copyPairs(pairs);
    for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
        auto* cube = pairs[index].parent;
        if (admitted(cube, cubeAdmitted)) {
            appendTags(prepared, index, cube);
        }
    }
    return prepared;
}

Frame projectLines(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
                   const CurrentPair& currentPair, bool vertical) {
    Frame frame;
    frame.strokes.reserve(prepared.lines.size() * 4);
    for (const auto& line : prepared.lines) {
        const bool current = currentPair && currentPair(line.firstPairIndex);
        if (line.path.empty()) {
            projectOrdinary(frame, line, bounds, zoom, current, vertical);
        } else {
            projectDeformed(frame, line, bounds, zoom, current, vertical);
        }
    }
    return frame;
}

Frame projectTags(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
                  const TagMetrics& tagMetrics, bool vertical) {
    Frame frame;
    appendProjectedTags(frame, prepared, bounds, zoom, tagMetrics, vertical);
    return frame;
}

Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
              const CurrentPair& currentPair, const TagMetrics& tagMetrics) {
    auto frame = projectLines(prepared, bounds, zoom, currentPair);
    appendProjectedTags(frame, prepared, bounds, zoom, tagMetrics, false);
    return frame;
}

}
