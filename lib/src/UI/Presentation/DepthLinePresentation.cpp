#include "DepthLinePresentation.h"

namespace DepthLinePresentation {
namespace {

float pixelOffset(int dimension) {
    return dimension == Vertex::Red ? -0.5f : dimension == Vertex::Blue ? 0.5f : 0.f;
}

Vertex2 projectPoint(const Vertex2& point, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom, float offset = 0.f) {
    return { ViewportGeometry::scaleX(point.x, bounds, zoom) + offset, ViewportGeometry::scaleY(point.y, bounds, zoom) };
}

void appendSegment(Frame& frame, Primitive primitive, const Vertex2& first, const Vertex2& last,
                   const Color& firstColour, const Color& lastColour) {
    frame.strokes.emplace_back();
    auto& stroke = frame.strokes.back();
    stroke.primitive = primitive;
    stroke.positions.resize(2);
    stroke.positions.x[0] = first.x;
    stroke.positions.y[0] = first.y;
    stroke.positions.x[1] = last.x;
    stroke.positions.y[1] = last.y;
    stroke.firstColour = firstColour;
    stroke.lastColour = lastColour;
}

void projectDeformed(Frame& frame, const Line& line, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    frame.strokes.emplace_back();
    auto& stroke = frame.strokes.back();
    stroke.primitive = Primitive::Strip;
    stroke.positions = line.positions;
    stroke.firstColour = line.colour.withAlpha(0.5f);
    stroke.lastColour = stroke.firstColour;
    auto positions = stroke.positions.buffers();
    ViewportGeometry::scaleX(positions.x, bounds, zoom);
    ViewportGeometry::scaleY(positions.y, bounds, zoom);
    const Vertex2 first(line.positions.x.front(), line.positions.y.front());
    const Vertex2 last(line.positions.x.back(), line.positions.y.back());
    const Color connector(0.4f, 0.4f, 0.4f, 0.5f);
    appendSegment(frame, Primitive::Line, projectPoint(line.first, bounds, zoom), projectPoint(first, bounds, zoom), connector, connector);
    appendSegment(frame, Primitive::Line, projectPoint(last, bounds, zoom), projectPoint(line.last, bounds, zoom), connector, connector);
}

void projectOrdinary(Frame& frame, const Line& line, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    const Vertex2 before(line.positions.x[0], line.positions.y[0]);
    const Vertex2 mid(line.positions.x[1], line.positions.y[1]);
    const Vertex2 after(line.positions.x[2], line.positions.y[2]);
    const auto first = projectPoint(before, bounds, zoom, line.pixelOffset);
    const auto middle = projectPoint(mid, bounds, zoom, line.pixelOffset);
    const auto last = projectPoint(after, bounds, zoom, line.pixelOffset);
    const auto edgeColour = line.colour.withAlpha(0.5f);
    appendSegment(frame, Primitive::Gradient, first, middle, edgeColour, line.colour);
    appendSegment(frame, Primitive::Gradient, middle, last, line.colour, edgeColour);
}

}

std::array<Color, dimensionCount> colours() {
    return { Color(0.6f, 0.55f, 0.f, 0.9f), Color(0.9f, 0.9f, 0.9f, 1.f), Color(),
             Color(0.6f, 0.1f, 0.1f, 0.9f), Color(0.15f, 0.35f, 0.75f, 1.f) };
}

Prepared Builder::prepare(const std::vector<ColorPoint>& points, const LinePathPreparation::Context& context,
                          const LinePathPreparation::Resources& resources, bool haveSpeed, const Visibility& visibility,
                          const std::function<bool(VertCube*)>& cubeAdmitted) {
    ++work.preparations;
    work.lineVisits += points.size();
    const auto palette = colours();
    Prepared prepared;
    prepared.lines.reserve(points.size());
    prepared.points.reserve(points.size() * 2);
    for (const auto& point : points) {
        if (point.cube != nullptr && cubeAdmitted && !cubeAdmitted(point.cube)) {
            continue;
        }
        const auto dimension = static_cast<std::size_t>(point.num);
        if (!visibility.lines[dimension]) {
            continue;
        }
        prepared.lines.emplace_back();
        auto& line = prepared.lines.back();
        line.first = point.before;
        line.last = point.after;
        line.colour = palette[dimension];
        const auto plan = LinePathPreparation::select(context,
                { point.before, point.after, point.cube, point.num, haveSpeed }, resources.guide);
        if (plan) {
            x.ensureSize(LinePathPreparation::resolution);
            y.ensureSize(LinePathPreparation::resolution);
            ramp.ensureSize(LinePathPreparation::resolution);
            BufferXY positions { x.withSize(LinePathPreparation::resolution), y.withSize(LinePathPreparation::resolution) };
            if (LinePathPreparation::prepareInto(positions, ramp.withSize(LinePathPreparation::resolution), *plan, resources)) {
                line.positions.resize(LinePathPreparation::resolution);
                auto owned = line.positions.buffers();
                positions.x.copyTo(owned.x);
                positions.y.copyTo(owned.y);
                line.kind = Kind::Deformed;
                ++work.deformedLines;
                work.producedPathPoints += line.positions.size();
                work.copiedPathPoints += line.positions.size();
                continue;
            }
        }
        line.positions.resize(3);
        line.positions.x[0] = point.before.x;
        line.positions.y[0] = point.before.y;
        line.positions.x[1] = point.mid.x;
        line.positions.y[1] = point.mid.y;
        line.positions.x[2] = point.after.x;
        line.positions.y[2] = point.after.y;
        line.pixelOffset = pixelOffset(point.num);
    }
    for (const auto& point : points) {
        const auto dimension = static_cast<std::size_t>(point.num);
        if (!visibility.points[dimension]) {
            continue;
        }
        for (const auto& position : { point.before, point.after }) {
            prepared.points.emplace_back();
            auto& endpoint = prepared.points.back();
            endpoint.position = position;
            endpoint.colour = palette[dimension];
        }
    }
    return prepared;
}

Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
              const ZoomRect& zoom, float pointDiameter) {
    Frame frame;
    frame.pointDiameter = pointDiameter;
    frame.strokes.reserve(prepared.lines.size() * 3);
    frame.points.reserve(prepared.points.size());
    for (const auto& line : prepared.lines) {
        if (line.kind == Kind::Deformed) {
            projectDeformed(frame, line, bounds, zoom);
        } else {
            projectOrdinary(frame, line, bounds, zoom);
        }
    }
    for (const auto& point : prepared.points) {
        frame.points.emplace_back();
        auto& endpoint = frame.points.back();
        endpoint.position = projectPoint(point.position, bounds, zoom);
        endpoint.colour = point.colour;
    }
    return frame;
}

}
