#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/VertexGuideEditing.h>
#include <Inter/VertexPropertySpec.h>
#include <UI/Presentation/VertexPropertiesPresentation.h>

namespace {

using Editing = VertexGuideEditing;
using Direction = VertexValueBatch::Direction;
using Values = std::array<float, Vertex::numElements>;

struct Fixture {
    ~Fixture() { mesh.destroy(); }

    VertCube* add() {
        auto* cube = new VertCube(&mesh);
        mesh.addCube(cube);
        return cube;
    }

    Mesh mesh { "VertexGuideEditing" };
};

std::vector<Values> values(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::copy_n(mesh.getVerts()[index]->values, Vertex::numElements, result[index].begin());
    }
    return result;
}

void requireValues(const Mesh& mesh, const std::vector<Values>& expected) {
    REQUIRE(mesh.getVerts().size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        REQUIRE(std::memcmp(mesh.getVerts()[index]->values, expected[index].data(), sizeof(Values)) == 0);
    }
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("Guide gain events preserve first-owner aliases float baselines and current-event work",
          "[vertex-guides][gain]") {
    Fixture fixture;
    auto* first = fixture.add();
    auto* second = fixture.add();
    Vertex unowned;
    const std::vector<Vertex*> logical { first->getVertex(0), first->getVertex(1), second->getVertex(1), &unowned };
    const auto owners = Editing::firstOwners(logical);
    REQUIRE(owners == std::vector<VertCube*> { first, first, second, nullptr });
    first->guideCurveAt(Vertex::Amp) = 2;
    second->guideCurveAt(Vertex::Amp) = 5;
    first->guideCurveGainAt(Vertex::Amp) = 0.25f;
    second->guideCurveGainAt(Vertex::Amp) = 0.35f;
    Editing editing;
    const auto summary = editing.summarize(logical, Editing::gains(*first), true);
    REQUIRE(summary.channels);
    REQUIRE((*summary.channels)[Vertex::Amp] == 2);
    REQUIRE(summary.gains[Vertex::Amp] == 0.25f);
    const auto down = editing.gainEvent(Editing::Phase::Down, Vertex::Amp, 0.25, { owners, true, false });
    REQUIRE(down.enabled);
    REQUIRE(down.effects.reduceDetail);
    REQUIRE_FALSE(down.effects.updateRaw);
    REQUIRE(down.ownerVisits == 0);
    const auto copies = MeshOperationDiagnostics::counts();
    float baseline = 0.25f;
    for (double request : { 0.9, 0.5123456789123 }) {
        float expectedFirst = first->guideCurveGainAt(Vertex::Amp);
        float expectedSecond = second->guideCurveGainAt(Vertex::Amp);
        for (auto* cube : owners) {
            if (cube != nullptr) {
                auto& expected = cube == first ? expectedFirst : expectedSecond;
                expected = juce::jlimit<float>(0.f, 1.f, expected + (request - baseline));
            }
        }
        const auto result = editing.gainEvent(Editing::Phase::Value, Vertex::Amp, request, { owners, true, false });
        REQUIRE(result.accepted);
        REQUIRE(result.changed);
        REQUIRE(result.ownerVisits == logical.size());
        REQUIRE(result.effects.updateRaw);
        REQUIRE(first->guideCurveGainAt(Vertex::Amp) == expectedFirst);
        REQUIRE(second->guideCurveGainAt(Vertex::Amp) == expectedSecond);
        baseline = static_cast<float>(request);
    }
    const auto end = editing.gainEvent(Editing::Phase::End, Vertex::Amp, 0.5123456789123, { owners, true, false });
    REQUIRE(end.effects.restoreDetail);
    REQUIRE(end.ownerVisits == 0);
    const auto empty = editing.summarize({}, std::nullopt, true);
    REQUIRE(empty.gains[Vertex::Amp] == 0.5f);
    REQUIRE(empty.channels);
    REQUIRE((*empty.channels)[Vertex::Amp] == -1);
    const float beforeEmpty = first->guideCurveGainAt(Vertex::Amp);
    const std::vector<VertCube*> one { first };
    REQUIRE(editing.gainEvent(Editing::Phase::Value, Vertex::Amp, 0.6, { one, true, false }).changed);
    REQUIRE(first->guideCurveGainAt(Vertex::Amp)
            == juce::jlimit<float>(0.f, 1.f, beforeEmpty + (0.6 - baseline)));
    const auto disabled = editing.gainEvent(Editing::Phase::Value, Vertex::Amp, 0.8, { one, false, false });
    REQUIRE_FALSE(disabled.enabled);
    REQUIRE_FALSE(disabled.changed);
    REQUIRE_FALSE(disabled.effects.updateRaw);
    const float beforeEnabled = first->guideCurveGainAt(Vertex::Amp);
    REQUIRE(editing.gainEvent(Editing::Phase::Value, Vertex::Amp, 0.9, { one, true, false }).accepted);
    REQUIRE(first->guideCurveGainAt(Vertex::Amp)
            == juce::jlimit<float>(0.f, 1.f, beforeEnabled + (0.9 - float(0.8))));
    for (int index = 0; index < 32; ++index) {
        fixture.add();
    }
    const auto repeatedDown = editing.gainEvent(Editing::Phase::Down, Vertex::Amp, 0.9, { owners, true, false });
    REQUIRE(repeatedDown.effects.reduceDetail);
    REQUIRE_FALSE(repeatedDown.effects.updateRaw);
    REQUIRE(repeatedDown.ownerVisits == 0);
    REQUIRE(editing.gainEvent(Editing::Phase::Value, Vertex::Amp, 0.7, { owners, true, false }).ownerVisits == 4);
    const auto null = editing.gainEvent(Editing::Phase::End, Vertex::Amp, 0.7, { owners, true, true });
    REQUIRE_FALSE(null.enabled);
    REQUIRE_FALSE(null.effects.restoreDetail);
    const auto pointSummary = editing.summarize({ &unowned }, std::nullopt, false);
    REQUIRE(pointSummary.gains[Vertex::Amp] == 0.f);
    REQUIRE_FALSE(pointSummary.channels);
    requireNoCopies(copies);
}

TEST_CASE("Guide assignments retain ordered shared owners and a complete atomic component inverse",
          "[vertex-guides][assignment]") {
    Fixture fixture;
    auto* first = fixture.add();
    auto* second = fixture.add();
    auto* shared = first->getVertex(0);
    second->getVertex(0)->removeOwner(second);
    REQUIRE(second->setVertex(shared, 0));
    shared->addOwner(second);
    for (auto* vertex : fixture.mesh.getVerts()) {
        vertex->values[Vertex::Curve] = 0.01f;
    }
    const auto original = values(fixture.mesh);
    const std::vector<Vertex*> logical { shared, first->getVertex(1), second->getVertex(1) };
    const auto mappings = Editing::captureMappings(logical, Vertex::Time);
    REQUIRE(mappings.size() == 4);
    REQUIRE(mappings[0].cube == first);
    REQUIRE(mappings[1].cube == second);
    REQUIRE(mappings[2].cube == first);
    REQUIRE(mappings[3].cube == second);
    const auto prepared = Editing::captureMappings(std::vector<VertCube*> { first, second, first, second }, Vertex::Time);
    REQUIRE(prepared.size() == mappings.size());
    const auto copies = MeshOperationDiagnostics::counts();
    auto packet = Editing::assign(fixture.mesh, prepared, 3, Vertex::Time);
    REQUIRE(packet);
    REQUIRE(packet->changed());
    REQUIRE(packet->steps.size() == 4);
    REQUIRE(packet->steps[0].sharpness.writes.size() == 8);
    REQUIRE(packet->steps[1].sharpness.writes.empty());
    REQUIRE(first->guideCurveAt(Vertex::Time) == 3);
    REQUIRE(second->guideCurveAt(Vertex::Time) == 3);
    for (auto* vertex : first->lineVerts) {
        REQUIRE(vertex->values[Vertex::Curve] == 1.f);
    }
    REQUIRE(second->getVertex(1)->values[Vertex::Curve] == 0.01f);
    const auto assigned = values(fixture.mesh);
    for (int replay = 0; replay < 2; ++replay) {
        REQUIRE(packet->apply(Direction::Inverse));
        requireValues(fixture.mesh, original);
        REQUIRE(first->guideCurveAt(Vertex::Time) == mappings[0].channel);
        REQUIRE(packet->apply(Direction::Forward));
        requireValues(fixture.mesh, assigned);
    }
    REQUIRE(packet->apply(Direction::Inverse));
    second->guideCurveAt(Vertex::Time) = 7;
    REQUIRE_FALSE(packet->apply(Direction::Forward));
    REQUIRE(first->guideCurveAt(Vertex::Time) == mappings[0].channel);
    REQUIRE(second->guideCurveAt(Vertex::Time) == 7);
    requireValues(fixture.mesh, original);
    second->guideCurveAt(Vertex::Time) = static_cast<char>(mappings[1].channel);
    REQUIRE(packet->apply(Direction::Forward));
    shared->values[Vertex::Curve] = 0.37f;
    const auto conflict = values(fixture.mesh);
    REQUIRE_FALSE(packet->apply(Direction::Inverse));
    REQUIRE(first->guideCurveAt(Vertex::Time) == 3);
    REQUIRE(second->guideCurveAt(Vertex::Time) == 3);
    requireValues(fixture.mesh, conflict);
    shared->values[Vertex::Curve] = 1.f;
    Editing::restoreMappings(fixture.mesh, mappings, Vertex::Time);
    REQUIRE(first->guideCurveAt(Vertex::Time) == mappings[0].channel);
    REQUIRE(second->guideCurveAt(Vertex::Time) == mappings[1].channel);
    requireValues(fixture.mesh, assigned);
    auto legacyRedo = Editing::assign(fixture.mesh, mappings, -1, Vertex::Time);
    REQUIRE(legacyRedo);
    REQUIRE(first->guideCurveAt(Vertex::Time) == -1);
    REQUIRE(legacyRedo->steps.front().sharpness.writes.empty());
    requireValues(fixture.mesh, assigned);
    requireNoCopies(copies);
}

TEST_CASE("Guide control facts preserve original choices hints reset and decibel formatting",
          "[vertex-guides][presentation]") {
    namespace Presentation = VertexPropertiesPresentation;
    const auto choices = Presentation::guideChoices(4);
    REQUIRE(choices.size() == 5);
    REQUIRE(choices.front().label == " ");
    REQUIRE(choices.front().channel == -1);
    for (const auto& choice : choices) {
        REQUIRE(choice.id == Presentation::guideId(choice.channel));
        REQUIRE(Presentation::guideChannel(choice.id) == choice.channel);
        if (choice.channel >= 0) {
            REQUIRE(choice.label == juce::String(choice.channel + 1));
        }
    }
    REQUIRE(Presentation::guideChannel(0) == -2);
    const auto& spec = Presentation::guideControl();
    REQUIRE(spec.minimum == 0.0);
    REQUIRE(spec.maximum == 1.0);
    REQUIRE(spec.reset == 0.5);
    REQUIRE(spec.colour == juce::Colour::greyLevel(0.4f));
    REQUIRE_FALSE(spec.drawValueText);
    REQUIRE(spec.indexed);
    REQUIRE(spec.compact);
    VertexPropertySpec properties;
    REQUIRE(Presentation::guideHelp(Vertex::Time, properties.dimensionNames)
            == "Set guide curve for Amp versus Phase");
    REQUIRE(Presentation::guideHelp(Vertex::Red, properties.dimensionNames)
            == "Set guide curve for Phase versus Red");
    REQUIRE(Presentation::guideHelp(Vertex::Curve, properties.dimensionNames)
            == "Set guide curve for Curve versus Time");
    auto original = StringFunction(1).mul(2.f).sub(1.f).mul(30.f);
    auto originalUnits = original.withPostString(" dB");
    for (double value : { 0.0, 0.5, 0.73456, 1.0 }) {
        REQUIRE(Presentation::gainText(value) == original.toString(value));
        REQUIRE(Presentation::gainText(value, true) == originalUnits.toString(value));
    }
}
