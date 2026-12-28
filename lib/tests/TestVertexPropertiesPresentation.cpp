#include <array>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/VertexPropertySpec.h>
#include <UI/Presentation/VertexPropertiesPresentation.h>

namespace {

namespace Presentation = VertexPropertiesPresentation;

// Frozen original resized recipe, including currently unported guide/gain slots.
Presentation::Layout originalLayout(int width, int height) {
    Presentation::Layout result;
    const int knobWidth = (height - 32) / 7;
    const int rightSize = knobWidth * 2 + 4;
    const std::array<int, 6> order { Vertex::Time, Vertex::Red, Vertex::Blue,
                                    Vertex::Phase, Vertex::Amp, Vertex::Curve };
    auto bounds = juce::Rectangle<int>(0, 0, width, height).reduced(0, 4);
    bounds.removeFromLeft(4);
    bounds.removeFromTop(5);
    bounds.removeFromTop(10);
    auto labelBounds = bounds.removeFromRight(rightSize);
    bounds.removeFromRight(4);
    for (int dimension : order) {
        result.scalarRects[dimension] = bounds.removeFromTop(knobWidth);
        auto guideBounds = labelBounds.removeFromTop(knobWidth);
        if (dimension != Vertex::Time) {
            result.guideRects[dimension] = guideBounds.removeFromLeft(juce::jmax(24, knobWidth));
            guideBounds.removeFromLeft(2);
            const int size = juce::jmin(guideBounds.getWidth(), guideBounds.getHeight());
            result.gainRects[dimension] = { guideBounds.getX(), guideBounds.getY(), size, size };
        }
        bounds.removeFromTop(2);
        labelBounds.removeFromTop(2);
    }
    bounds.removeFromTop(knobWidth + 2);
    result.sliderArea = { result.scalarRects[Vertex::Time].getPosition(), result.scalarRects[Vertex::Curve].getBottomRight() };
    auto guideBounds = labelBounds.removeFromTop(knobWidth);
    result.guideRects[Vertex::Time] = guideBounds.removeFromLeft(juce::jmax(24, knobWidth));
    guideBounds.removeFromLeft(2);
    const int size = juce::jmin(guideBounds.getWidth(), guideBounds.getHeight());
    result.gainRects[Vertex::Time] = { guideBounds.getX(), guideBounds.getY(), size, size };
    result.gainArea = { result.gainRects[Vertex::Red].getPosition(), result.gainRects[Vertex::Time].getBottomRight() };
    result.guideArea = { result.guideRects[Vertex::Red].getPosition(), result.guideRects[Vertex::Time].getBottomRight() };
    result.componentOutline = result.guideRects[Vertex::Time].withX(result.scalarRects[Vertex::Time].getX())
            .withWidth(result.scalarRects[Vertex::Time].getWidth());
    return result;
}

struct Cubes {
    ~Cubes() { mesh.destroy(); }

    VertCube* add() {
        auto* cube = new VertCube(&mesh);
        mesh.addCube(cube);
        return cube;
    }

    Mesh mesh { "PropertyInspection" };
};

}

TEST_CASE("Vertex Properties retains original scalar layout future slots and caption placement",
          "[vertex-properties][presentation]") {
    for (const auto extent : { juce::Point<int>(219, 211), juce::Point<int>(180, 220),
                               juce::Point<int>(200, 250), juce::Point<int>(137, 142) }) {
        CAPTURE(extent.x, extent.y);
        const auto actual = Presentation::layout(extent.x, extent.y);
        const auto expected = originalLayout(extent.x, extent.y);
        REQUIRE(actual.scalarRects == expected.scalarRects);
        REQUIRE(actual.guideRects == expected.guideRects);
        REQUIRE(actual.gainRects == expected.gainRects);
        REQUIRE(actual.sliderArea == expected.sliderArea);
        REQUIRE(actual.guideArea == expected.guideArea);
        REQUIRE(actual.gainArea == expected.gainArea);
        REQUIRE(actual.componentOutline == expected.componentOutline);
        const auto measure = [](const juce::String& value) { return float(value.length()) * 5.25f; };
        const auto labels = Presentation::labels(actual, "component curve", measure);
        const auto& time = expected.scalarRects[Vertex::Time];
        const auto& curve = expected.scalarRects[Vertex::Curve];
        const auto& guide = expected.guideRects[Vertex::Red];
        const auto& gain = expected.gainRects[Vertex::Red];
        REQUIRE(labels.title.baseline == juce::Point<int>(
                int(time.getCentreX() - measure("vertex params") / 2), time.getY() - 5));
        REQUIRE(labels.component.baseline == juce::Point<int>(
                curve.getX() + (curve.getWidth() - int(measure("component curve")) - 5),
                curve.getY() + curve.getHeight() * 3 / 2 + 5));
        const int guideX = int(time.getRight() + 1 + (guide.getWidth() - measure("GUIDE")) / 2);
        REQUIRE(labels.guideTop.baseline == juce::Point<int>(guideX + 14, time.getY() - 7));
        REQUIRE(labels.guideBottom.baseline == juce::Point<int>(guideX, time.getY() + 4));
        const auto gainText = guide.getWidth() < 20 ? "gn" : "gain";
        REQUIRE(labels.gain.value == gainText);
        REQUIRE(labels.gain.baseline == juce::Point<int>(
                int(guide.getRight() + 1 + (gain.getWidth() - measure(gainText)) / 2), time.getY() + 4));
        REQUIRE(labels.title.shadow);
        REQUIRE(labels.title.brightness == 0.65f);
        REQUIRE_FALSE(labels.component.shadow);
        REQUIRE(labels.component.ink == juce::Colour::greyLevel(0.55f));
    }
}

TEST_CASE("Vertex Properties shares original mesh and point-list applicability without changing input range",
          "[vertex-properties][context]") {
    const VertexPropertySpec defaults;
    const auto time = VertexPropertySpec::componentMesh();
    const auto guide = VertexPropertySpec::pointList();
    const std::array<juce::String, 6> meshNames { "Time", "Phase", "Amp", "Red", "Blue", "Curve" };
    const std::array<juce::String, 6> pointNames { "", "x", "y", "", "", "Curve" };
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        REQUIRE(defaults.dimensionNames[dimension] == meshNames[dimension]);
        REQUIRE(time.dimensionNames[dimension] == meshNames[dimension]);
        REQUIRE(time.sliderApplicable[dimension]);
        REQUIRE(time.guideCurveApplicable[dimension]);
        REQUIRE(guide.dimensionNames[dimension] == pointNames[dimension]);
        REQUIRE(guide.sliderApplicable[dimension] ==
                (dimension == Vertex::Phase || dimension == Vertex::Amp || dimension == Vertex::Curve));
        REQUIRE_FALSE(guide.guideCurveApplicable[dimension]);
        const auto& row = Presentation::row(dimension);
        REQUIRE(row.minimum == 0.0);
        REQUIRE(row.maximum == 1.0);
        REQUIRE(row.keyboardStep == 0.01);
    }
    REQUIRE_FALSE(defaults.ampVsPhaseApplicable);
    REQUIRE(time.ampVsPhaseApplicable);
    REQUIRE_FALSE(guide.ampVsPhaseApplicable);
    REQUIRE_FALSE(time.isEnvelope);
    REQUIRE_FALSE(guide.isEnvelope);
    REQUIRE(Presentation::curveCaption(false) == "curve");
    REQUIRE(Presentation::curveCaption(true) == "Dfrm gain");
    REQUIRE(Presentation::componentCaption(false) == "--");
    REQUIRE(Presentation::componentCaption(true) == "component curve");
}

TEST_CASE("Vertex Properties inspection preserves first-owner channels instead of an unused common-selection scan",
          "[vertex-properties][inspection]") {
    juce::ScopedJuceInitialiser_GUI gui;
    Cubes fixture;
    auto* first = fixture.add();
    auto* other = fixture.add();
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        first->guideCurveAt(dimension) = static_cast<char>(dimension + 1);
        other->guideCurveAt(dimension) = static_cast<char>(dimension + 9);
    }
    const std::vector<Vertex*> selected { first->getVertex(0), other->getVertex(0), first->getVertex(0) };
    const auto inspection = VertexPropertySpec::inspectSelection(selected, true, 1);
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        REQUIRE(inspection.guideChannels[dimension] == dimension + 1);
    }
    REQUIRE(inspection.curveUsesGuideGain);
    REQUIRE_FALSE(VertexPropertySpec::inspectSelection(selected, true, 0).curveUsesGuideGain);
    REQUIRE_FALSE(VertexPropertySpec::inspectSelection(selected, true, 2).curveUsesGuideGain);
    const auto pointList = VertexPropertySpec::inspectSelection(selected, false, 1);
    REQUIRE_FALSE(pointList.curveUsesGuideGain);
    const std::array<int, Vertex::numElements> noGuides { -1, -1, -1, -1, -1, -1 };
    REQUIRE(pointList.guideChannels == noGuides);
    Vertex detached;
    REQUIRE(VertexPropertySpec::inspectSelection({ &detached, selected.front() }, true, 1).guideChannels == noGuides);
    REQUIRE(VertexPropertySpec::inspectSelection({}, true, 1).guideChannels == noGuides);
    first->guideCurveAt(Vertex::Time) = -1;
    REQUIRE_FALSE(VertexPropertySpec::inspectSelection(selected, true, 1).curveUsesGuideGain);

    juce::ComboBox component;
    component.setSelectedId(1, juce::dontSendNotification);
    REQUIRE(component.getSelectedId() == 0);
    const auto caption = [&](std::size_t closest) {
        return Presentation::curveCaption(VertexPropertySpec::curveUsesGuideGain(
                closest, component.getSelectedId() == 1));
    };
    REQUIRE(caption(1) == "Dfrm gain");
    component.addItem(" ", 1);
    component.setSelectedId(1, juce::dontSendNotification);
    REQUIRE(caption(1) == "curve");
    component.addItem("1", 2);
    component.setSelectedId(2, juce::dontSendNotification);
    REQUIRE(caption(1) == "Dfrm gain");
    REQUIRE(caption(0) == "curve");
    REQUIRE(caption(2) == "curve");
}
