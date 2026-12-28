#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Curve.h>
#include <Curve/Mesh/VertCube.h>
#include <UI/Presentation/CurveGuideTagPresentation.h>

namespace {

namespace Tags = CurveGuideTagPresentation;

Tags::Prepared frozenCello(bool amplitude) {
    // Literal owning facts from sealed C1 curve-guide-tags-{projection,mapping-preview}-v1.json.
    const std::array<int, Vertex::numElements> channels { -1, 1, amplitude ? 0 : -1, -1, -1, -1 };
    const float y = amplitude ? 0.53035843372345f : 0.530465960502625f;
    return { { { { -0.525578022003174f, y },
                 { -0.528688549995422f, 0.482078850269318f }, channels },
               { { 0.474422007799149f, y },
                 { 0.471311450004578f, 0.482078850269318f }, channels } } };
}

}

TEST_CASE("Curve Guide tags project sealed original ordered colors atlas rectangles fonts and offscreen anchors exactly",
          "[curve-guide-tags][presentation][original]") {
    const ViewportGeometry::Bounds bounds { 600, 260 };
    const Tags::TagMetrics small { { 0, 0, 5, 7 }, { 5, 0, 5, 7 } };
    const auto multiple = Tags::project(frozenCello(true), bounds, ZoomRect(), small);
    REQUIRE(multiple.tags.size() == 4);
    const std::array<juce::Rectangle<float>, 4> expected {
        juce::Rectangle<float> { -316, 109, 5, 7 }, { -311, 110, 5, 7 },
        { 284, 109, 5, 7 }, { 289, 110, 5, 7 }
    };
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        const bool amplitude = (index & 1) != 0;
        REQUIRE(multiple.tags[index].bounds == expected[index]);
        REQUIRE(multiple.tags[index].source == small[amplitude ? 0 : 1]);
        REQUIRE(multiple.tags[index].dimension == (amplitude ? Vertex::Amp : Vertex::Phase));
        REQUIRE(multiple.tags[index].channel == (amplitude ? 0 : 1));
        REQUIRE(multiple.tags[index].colour == (amplitude ? Color(0.65f, 0.7f, 0.4f) : Color(0.65f, 0.6f, 0.4f)));
    }
    const Tags::TagMetrics large { { 0, 0, 7, 12 }, { 7, 0, 7, 12 } };
    const std::array<ZoomRect, 3> views { ZoomRect(), ZoomRect(0.375f, 0, 0.5f, 1),
                                       ZoomRect(0.5f, 0, 0.3125f, 1) };
    const std::array<std::array<juce::Rectangle<float>, 2>, 3> originals {{
        { juce::Rectangle<float> { -315, 98, 7, 12 }, { 285, 98, 7, 12 } },
        { juce::Rectangle<float> { -1078, 99, 7, 12 }, { 122, 99, 7, 12 } },
        { juce::Rectangle<float> { -1963, 100, 7, 12 }, { -43, 100, 7, 12 } }
    }};
    const auto prepared = frozenCello(false);
    const auto* storage = prepared.anchors.data();
    Tags::Counts work;
    for (std::size_t view = 0; view < views.size(); ++view) {
        const auto frame = Tags::project(prepared, bounds, views[view], large, &work);
        REQUIRE(frame.tags.size() == 2);
        REQUIRE(frame.tags[0].bounds == originals[view][0]);
        REQUIRE(frame.tags[1].bounds == originals[view][1]);
        REQUIRE(prepared.anchors.data() == storage);
    }
    REQUIRE(work.preparations == 0);
    REQUIRE(work.projections == 3);
    REQUIRE(work.anchorVisits == 6);
    REQUIRE(work.producedTags == 6);
}

TEST_CASE("Curve Guide capture excludes null retired and denied cubes while invalid atlas channels stay skipped in order",
          "[curve-guide-tags][presentation][admission][lifetime]") {
    auto cube = std::make_unique<VertCube>();
    cube->guideCurveAt(Vertex::Phase) = 1;
    cube->guideCurveAt(Vertex::Amp) = 32;
    cube->guideCurveAt(Vertex::Curve) = 1;
    std::vector<Curve> curves;
    curves.reserve(2);
    curves.emplace_back(Intercept(0, 0), Intercept(0.4f, 0.5f, cube.get()), Intercept(1, 1));
    curves.back().tp.d = { 0.3f, 0.4f };
    curves.emplace_back(Intercept(0, 0), Intercept(0.4f, 0.5f), Intercept(1, 1));
    curves.back().tp.d = { 0.3f, 0.4f };
    const auto prepared = Tags::prepare(curves);
    REQUIRE(prepared.anchors.size() == 1);
    const Tags::TagMetrics metrics { { 0, 0, 5, 7 }, { 5, 0, 5, 7 } };
    const auto frame = Tags::project(prepared, { 600, 260 }, ZoomRect(), metrics);
    REQUIRE(frame.tags.size() == 2);
    REQUIRE(frame.tags[0].dimension == Vertex::Phase);
    REQUIRE(frame.tags[1].dimension == Vertex::Curve);
    REQUIRE(frame.tags[0].channel == 1);
    REQUIRE(frame.tags[1].channel == 1);
    REQUIRE(Tags::project(prepared, { 600, 260 }, ZoomRect(), {}).tags.empty());
    auto* retired = cube.get();
    cube.reset();
    // Snapshot curves legitimately outlive their former topology. Admission
    // must reject the retired identity before inspecting its former storage.
    int checks {};
    const auto denied = Tags::prepare(curves, [&](VertCube* candidate) {
        ++checks;
        REQUIRE(candidate == retired);
        return false;
    });
    REQUIRE(checks == 1);
    REQUIRE(denied.anchors.empty());
    REQUIRE(prepared.anchors.size() == 1);
    REQUIRE(Tags::project(prepared, { 600, 260 }, ZoomRect(), metrics).tags.size() == 2);
}
