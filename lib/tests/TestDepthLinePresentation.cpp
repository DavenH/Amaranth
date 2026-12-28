#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/GuideCurveProvider.h>
#include <UI/Presentation/DepthLinePresentation.h>

namespace {

struct Paths {
    alignas(64) std::array<float, LinePathPreparation::resolution> x {};
    alignas(64) std::array<float, LinePathPreparation::resolution> y {};
    alignas(64) std::array<float, LinePathPreparation::resolution> ramp {};

    BufferXY output() {
        return { Buffer<float>(x.data(), int(x.size())), Buffer<float>(y.data(), int(y.size())) };
    }

    Buffer<float> scratch() {
        return { ramp.data(), int(ramp.size()) };
    }
};

}

TEST_CASE("Depth paths preserve original guide gates and constant-table 2D and 3D branches", "[depth-lines][line-path]") {
    using namespace LinePathPreparation;
    Paths paths;
    VertCube cube;
    LinePathPreparation::Line line { { 0.25f, 0.5f }, { 0.75f, 0.75f }, &cube, Vertex::Time, true };
    Context context;
    Resources resources;
    REQUIRE_FALSE(select(context, line, resources.guide));

    context.xDimension = Vertex::Time;
    context.yDimension = Vertex::Phase;
    auto plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE(plan->needsScratch());
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    REQUIRE(paths.x.front() == line.first.x);
    REQUIRE(paths.y.front() == line.first.y);
    const float inverseSize = 1 / float(resolution - 0.5);

    std::array<float, GuideCurveProvider::tableSize> phase;
    std::array<float, GuideCurveProvider::tableSize> amplitude;
    phase.fill(0.125f);
    amplitude.fill(-0.25f);
    cube.guideCurveAt(Vertex::Phase) = 0;
    cube.guideCurveAt(Vertex::Amp) = 1;
    resources.guide = [&](int channel) {
        if (channel == 0) {
            return Buffer<float>(phase.data(), int(phase.size()));
        }
        if (channel == 1) {
            return Buffer<float>(amplitude.data(), int(amplitude.size()));
        }
        return Buffer<float>();
    };
    context.xDimension = Vertex::Phase;
    context.yDimension = Vertex::Amp;
    line.haveSpeed = false;
    plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE_FALSE(plan->needsScratch());
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    Paths expected;
    expected.output().x.ramp(line.first.x, (line.last.x - line.first.x) * inverseSize).add(0.125f);
    expected.output().y.ramp(line.first.y, (line.last.y - line.first.y) * inverseSize).add(-0.25f);
    REQUIRE(paths.x == expected.x);
    REQUIRE(paths.y == expected.y);

    std::array<float, resolution> speed;
    Buffer<float>(speed.data(), int(speed.size())).ramp(0.f, 1.f / float(resolution));
    resources.scratchPanel = { speed.data(), int(speed.size()) };
    line.haveSpeed = true;
    plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    for (int index : { 0, 64, 128, 255 }) {
        CAPTURE(index);
        REQUIRE(paths.x[std::size_t(index)] == 0.125f + speed[std::size_t(index)] * 0.5f + 0.25f);
        REQUIRE(paths.y[std::size_t(index)] == -0.25f + speed[std::size_t(index)] * 0.25f + 0.5f);
    }

    context.xDimension = Vertex::Time;
    context.yDimension = Vertex::Phase;
    plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    for (int index : { 0, 64, 128, 255 }) {
        CAPTURE(index);
        const int speedIndex = juce::jlimit(0, resolution - 1,
                int(0.25f * float(resolution - 1) + 0.5f * float(resolution - 1) * inverseSize * index));
        REQUIRE(paths.y[std::size_t(index)] == 0.125f + speed[std::size_t(speedIndex)] * 0.25f + 0.5f);
    }

    resources.scratchPanel = {};
    plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    const auto beforeHidden = paths.y;
    std::array<Vertex, VertCube::numVerts> vertices;
    for (int index = 0; index < int(vertices.size()); ++index) {
        bool timePole;
        bool redPole;
        bool bluePole;
        VertCube::getPoles(index, timePole, redPole, bluePole);
        auto& vertex = vertices[std::size_t(index)];
        vertex[Vertex::Time] = float(timePole);
        vertex[Vertex::Red] = float(redPole);
        vertex[Vertex::Blue] = float(bluePole);
        cube.lineVerts[index] = &vertex;
    }
    std::array<float, GuideCurveProvider::tableSize> red;
    Buffer<float>(red.data(), int(red.size())).ramp(0.f, 1.f / float(red.size() - 1));
    cube.guideCurveAt(Vertex::Red) = 2;
    const auto previousGuide = resources.guide;
    resources.guide = [&](int channel) {
        return channel == 2 ? Buffer<float>(red.data(), int(red.size())) : previousGuide(channel);
    };
    context.morph.red.setValueDirect(0.25f);
    context.morph.red.setSmoothingActivity(true);
    context.morph.red = 0.75f;
    plan = select(context, line, resources.guide);
    REQUIRE(plan);
    REQUIRE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    const float offset = red[std::size_t(int(0.25f * float(red.size() - 1)))];
    for (int index = 0; index < resolution; ++index) {
        REQUIRE(paths.y[std::size_t(index)] == beforeHidden[std::size_t(index)] + offset);
    }
    REQUIRE(context.morph.red.getCurrentValue() == 0.25f);
    REQUIRE(context.morph.red.getTargetValue() == 0.75f);

    resources.guide = {};
    REQUIRE_FALSE(prepareInto(paths.output(), paths.scratch(), *plan, resources));
    context.guideApplicable = false;
    context.speedApplicable = false;
    REQUIRE_FALSE(select(context, line, resources.guide));
}

TEST_CASE("Depth presentation owns world geometry and keeps ordinary offsets separate from endpoint pixels", "[depth-lines][presentation]") {
    using namespace DepthLinePresentation;
    const std::vector<ColorPoint> points {
        { nullptr, { 0.125f, 0.25f }, { 0.5f, 0.5f }, { 0.875f, 0.75f }, Vertex::Red },
        { nullptr, { 0.25f, 0.125f }, { 0.5f, 0.5f }, { 0.75f, 0.875f }, Vertex::Blue }
    };
    Builder builder;
    const auto prepared = builder.prepare(points, {}, {}, false);
    REQUIRE(prepared.lines.size() == 2);
    REQUIRE(prepared.points.size() == 4);
    const auto work = builder.counts();
    const ViewportGeometry::Bounds bounds { 600, 260, 16, 7, 4 };
    ZoomRect zoom;
    zoom.x = 0.1f;
    zoom.y = 0.15f;
    zoom.w = 0.8f;
    zoom.h = 0.7f;
    const auto frame = project(prepared, bounds, zoom, 3.f);
    REQUIRE(frame.strokes.size() == 4);
    REQUIRE(frame.points.size() == 4);
    REQUIRE(frame.pointDiameter == 3.f);
    REQUIRE(frame.lineWidth == 1.f);
    REQUIRE(frame.strokes[0].primitive == Primitive::Gradient);
    REQUIRE(frame.strokes[0].firstColour == Color(0.6f, 0.1f, 0.1f, 0.5f));
    REQUIRE(frame.strokes[0].lastColour == Color(0.6f, 0.1f, 0.1f, 0.9f));
    REQUIRE(frame.strokes[1].lastColour == Color(0.6f, 0.1f, 0.1f, 0.5f));
    REQUIRE(frame.strokes[2].lastColour == Color(0.15f, 0.35f, 0.75f, 1.f));
    REQUIRE(frame.strokes[0].positions.x[0] == ViewportGeometry::scaleX(points[0].before.x, bounds, zoom) - 0.5f);
    REQUIRE(frame.strokes[2].positions.x[0] == ViewportGeometry::scaleX(points[1].before.x, bounds, zoom) + 0.5f);
    REQUIRE(frame.points[0].position.x == ViewportGeometry::scaleX(points[0].before.x, bounds, zoom));
    REQUIRE(frame.points[2].position.x == ViewportGeometry::scaleX(points[1].before.x, bounds, zoom));
    REQUIRE(frame.points[0].position.y == ViewportGeometry::scaleY(points[0].before.y, bounds, zoom));
    REQUIRE(builder.counts().preparations == work.preparations);
    REQUIRE(builder.counts().lineVisits == work.lineVisits);

    Visibility visibility;
    visibility.lines[Vertex::Red] = false;
    visibility.points[Vertex::Blue] = false;
    const auto filtered = builder.prepare(points, {}, {}, false, visibility);
    REQUIRE(filtered.lines.size() == 1);
    REQUIRE(filtered.points.size() == 2);
    REQUIRE(filtered.lines[0].colour == Color(0.15f, 0.35f, 0.75f, 1.f));
    REQUIRE(filtered.points[0].colour == Color(0.6f, 0.1f, 0.1f, 0.9f));

    Prepared guided;
    {
        VertCube cube;
        cube.guideCurveAt(Vertex::Phase) = 0;
        std::array<float, GuideCurveProvider::tableSize> phase;
        phase.fill(0.125f);
        LinePathPreparation::Resources resources;
        resources.guide = [&](int channel) {
            return channel == 0 ? Buffer<float>(phase.data(), int(phase.size())) : Buffer<float>();
        };
        guided = builder.prepare({ { &cube, { 0.25f, 0.25f }, { 0.5f, 0.5f }, { 0.75f, 0.75f }, Vertex::Time } },
                                 {}, resources, false);
        phase.fill(0.875f);
    }
    REQUIRE(guided.lines.size() == 1);
    REQUIRE(guided.lines[0].kind == Kind::Deformed);
    REQUIRE(guided.lines[0].positions.size() == LinePathPreparation::resolution);
    REQUIRE(guided.lines[0].positions.x.front() == 0.375f);
    REQUIRE(builder.counts().deformedLines == 1);
    REQUIRE(builder.counts().producedPathPoints == LinePathPreparation::resolution);
    REQUIRE(builder.counts().copiedPathPoints == LinePathPreparation::resolution);
    const auto guidedFrame = project(guided, bounds, zoom, 3.f);
    REQUIRE(guidedFrame.strokes.size() == 3);
    REQUIRE(guidedFrame.strokes[0].primitive == Primitive::Strip);
    REQUIRE(guidedFrame.strokes[0].firstColour == Color(0.6f, 0.55f, 0.f, 0.5f));
    REQUIRE(guidedFrame.strokes[1].primitive == Primitive::Line);
    REQUIRE(guidedFrame.strokes[1].firstColour == Color(0.4f, 0.4f, 0.4f, 0.5f));
    REQUIRE(guidedFrame.strokes[1].positions.x[0] == ViewportGeometry::scaleX(0.25f, bounds, zoom));
    REQUIRE(guidedFrame.strokes[1].positions.x[1] == ViewportGeometry::scaleX(0.375f, bounds, zoom));
    REQUIRE(guidedFrame.points[0].position.x == ViewportGeometry::scaleX(0.25f, bounds, zoom));
}
