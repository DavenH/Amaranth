#include <array>

#include <catch2/catch_test_macros.hpp>

#include <App/SingletonRepo.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/PathRepo.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/Interactor.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Panel3D.h>
#include <UI/Presentation/LinePathPreparation.h>

TEST_CASE("Panel line paths use phase guide assignments for time and frequency rails", "[panel][guide]") {
    VertCube cube;
    cube.guideCurveAt(Vertex::Time) = 2;
    cube.guideCurveAt(Vertex::Phase) = 5;
    cube.guideCurveAt(Vertex::Red) = 7;
    cube.guideCurveAt(Vertex::Blue) = 11;

    REQUIRE(LinePathPreparation::phaseGuideDimension(Vertex::Time) == Vertex::Phase);
    REQUIRE(LinePathPreparation::phaseGuideChannel(cube, Vertex::Time) == 5);
    REQUIRE(LinePathPreparation::phaseGuideChannel(cube, Vertex::Time) != 2);

    REQUIRE(LinePathPreparation::phaseGuideDimension(Vertex::Phase) == Vertex::Phase);
    REQUIRE(LinePathPreparation::phaseGuideChannel(cube, Vertex::Phase) == 5);

    REQUIRE(LinePathPreparation::phaseGuideDimension(Vertex::Red) == Vertex::Red);
    REQUIRE(LinePathPreparation::phaseGuideChannel(cube, Vertex::Red) == 7);

    REQUIRE(LinePathPreparation::phaseGuideDimension(Vertex::Blue) == Vertex::Blue);
    REQUIRE(LinePathPreparation::phaseGuideChannel(cube, Vertex::Blue) == 11);
}

namespace {

class RailInput final : public Interactor {
public:
    RailInput(SingletonRepo& repo, MorphPositioner& morph) :
            SingletonAccessor(&repo, "RailInput")
        ,   Interactor(&repo, "RailInput", Dimensions(Vertex::Time, Vertex::Phase)) {
        positioner = &morph;
    }
};

class RailPanel final : public Panel3D {
public:
    RailPanel(SingletonRepo& repo, Interactor& input) :
            SingletonAccessor(&repo, "RailPanel")
        ,   Panel3D(&repo, "RailPanel", nullptr, CommonEnums::Null, true, false) {
        phase.fill(0.125f);
        speedApplicable = false;
        setInteractor(&input);
    }

    ~RailPanel() override {
        setInteractor(nullptr);
    }

    Buffer<Float32> getLineGuideTable(int channel) override {
        return channel == 0 ? Buffer<float>(phase.data(), int(phase.size())) : Buffer<float>();
    }

    using Panel3D::prepareSurfaceLines;

    int interceptLinePrimaryDimension() override { return Vertex::Time; }

private:
    std::array<float, GuideCurveProvider::tableSize> phase;
};

}

TEST_CASE("Panel3D line paths retain the host's virtual guide-table boundary", "[panel][guide][line-path]") {
    juce::ScopedJuceInitialiser_GUI gui;
    SingletonRepo repo;
    PathRepo paths(&repo);
    repo.addExternal(&paths);
    MorphPositioner morph;
    RailInput input(repo, morph);
    RailPanel panel(repo, input);
    VertCube cube;
    cube.guideCurveAt(Vertex::Phase) = 0;
    const auto prepared = panel.prepareSurfaceLines({
        { 0.25f, 0.5f, &cube, false }, { 0.75f, 0.75f, &cube, true }
    });
    REQUIRE(prepared.lines.size() == 1);
    const auto& path = prepared.lines.front().path;
    REQUIRE(path.size() == Panel::linestripRes);
    REQUIRE(path.x.front() == 0.25f);
    REQUIRE(path.y.front() == 0.625f);
    REQUIRE(path.x.back() > path.x.front());
    REQUIRE(path.y.back() > path.y.front());
}
