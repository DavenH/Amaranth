#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Algo/AutoModeller.h>
#include <Algo/Resampling.h>
#include <Curve/Curve.h>
#include <Curve/Mesh/Vertex.h>
#include <Inter/PencilInteraction.h>

namespace {

std::uint32_t bits(float value) {
    std::uint32_t result {};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

struct CurveTableScope {
    CurveTableScope() { Curve::calcTable(); }
    ~CurveTableScope() { Curve::deleteTable(); }
};

}

TEST_CASE("Pencil sparse interpolation preserves scalar lerp bits and original touched-point intent",
          "[interaction][pencil][original-parity]") {
    std::array<float, 257> positions {};
    Buffer<float>(positions.data(), static_cast<int>(positions.size())).ramp(-0.1f, 0.0047f);
    positions[0] = 0.f;
    positions[1] = 1.f;
    positions[2] = 0.2117751688f;
    positions[3] = 0.2897292376f;
    std::array<float, 257> result {};
    for (const auto& line : std::array<std::array<float, 4>, 5> {{
            { 0.1f, 0.2f, 0.25f, 0.8f }, { 0.25f, 0.8f, 0.39f, 0.72f },
            { 0.95f, 0.4f, 0.05f, 0.2f }, { 0.2f, -0.3f, 0.2f, 1.2f },
            { -0.7f, 1.3f, 1.7f, -0.3f }
    }}) {
        Resampling::lerp(line[0], line[1], line[2], line[3],
                { positions.data(), static_cast<int>(positions.size()) },
                { result.data(), static_cast<int>(result.size()) });
        for (std::size_t index = 0; index < positions.size(); ++index) {
            const float expected = Resampling::lerp(line[0], line[1], line[2], line[3], positions[index]);
            CAPTURE(line, index, result[index], expected);
            REQUIRE(bits(result[index]) == bits(expected));
        }
    }

    std::vector<std::unique_ptr<Vertex>> owned;
    std::vector<Vertex*> vertices;
    for (float phase : { 0.8f, 0.2f, 0.4f, 0.f, 1.f }) {
        owned.push_back(std::make_unique<Vertex>(phase, 0.5f));
        vertices.push_back(owned.back().get());
    }
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp);
    std::size_t visited {};
    const auto touched = PencilInteraction::editProposals(vertices, dimensions,
            { { 0.1f, 0.5f }, { 0.5f, 0.5f } }, &visited);
    REQUIRE(visited == vertices.size());
    REQUIRE(touched.size() == 2);
    REQUIRE(touched[0].index == 1);
    REQUIRE(touched[1].index == 2);
    for (const auto& edit : touched) {
        REQUIRE(edit.vertex == vertices[edit.index]);
        REQUIRE_FALSE(edit.delta.changed());
    }
    REQUIRE(PencilInteraction::editProposals(vertices, dimensions,
            { { 0.2f, 0.1f }, { 0.2f, 0.9f } }, &visited).empty());
    REQUIRE(visited == 0);
    const auto clipped = PencilInteraction::editProposals(vertices, dimensions, { { 1.f, 1.5f }, { 0.f, -0.5f } });
    REQUIRE(clipped.size() == vertices.size());
    for (const auto& edit : clipped) {
        const float expected = juce::jlimit(0.f, 1.f,
                Resampling::lerp(0.f, -0.5f, 1.f, 1.5f, edit.vertex->values[Vertex::Phase]));
        REQUIRE(bits(edit.delta.after) == bits(expected));
    }
}

TEST_CASE("Pencil path retains original button precedence smoothing cap and seeded fitter",
          "[interaction][pencil][original-parity]") {
    using PencilInteraction::Action;
    REQUIRE(PencilInteraction::action(true, false, false) == Action::Edit);
    REQUIRE(PencilInteraction::action(false, true, false) == Action::Create);
    REQUIRE(PencilInteraction::action(true, false, true) == Action::Create);
    REQUIRE(PencilInteraction::action(false, true, true) == Action::Edit);
    REQUIRE(PencilInteraction::action(true, true, false) == Action::Create);
    REQUIRE(PencilInteraction::action(true, true, true) == Action::Create);
    REQUIRE(PencilInteraction::action(false, false, false) == Action::Idle);

    std::vector<Vertex2> path;
    REQUIRE(PencilInteraction::appendPath(path, { 0.1f, 0.2f }, { 0.25f, 0.8f }, PencilInteraction::defaultSmoothing));
    REQUIRE(path.size() == 2);
    REQUIRE(path.front() == Vertex2(0.1f, 0.2f));
    REQUIRE(path.back() == Vertex2(0.25f, 0.8f));
    REQUIRE(PencilInteraction::appendPath(path, { 0.25f, 0.8f }, { 0.95f, 0.4f }, PencilInteraction::defaultSmoothing));
    REQUIRE(path.back() == Vertex2(0.25f, 0.8f)
            + (Vertex2(0.95f, 0.4f) - Vertex2(0.25f, 0.8f)) * 0.2f);
    PencilInteraction::appendEndpoint(path, { 0.95f, 0.4f });
    REQUIRE(path.back() == Vertex2(0.95f, 0.4f));

    CurveTableScope curveTable;
    auto samePath = path;
    AutoModeller original(713);
    AutoModeller prepared(713);
    const auto expected = original.modelToPath(path, 1.f, false);
    const auto actual = prepared.modelToPath(samePath, 1.f, false);
    REQUIRE(expected.size() >= 2);
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        REQUIRE(bits(actual[index].x) == bits(expected[index].x));
        REQUIRE(bits(actual[index].y) == bits(expected[index].y));
        REQUIRE(bits(actual[index].shp) == bits(expected[index].shp));
    }

    std::vector<Vertex2> vertical { { 0.2f, 0.9f }, { 0.2f, 0.2f }, { 0.2f, 0.6f } };
    const auto originalVertical = vertical;
    REQUIRE(original.modelToPath(vertical, 1.f, false).empty());
    REQUIRE(vertical == originalVertical);
    const auto afterRejected = original.modelToPath(path, 1.f, false);
    const auto uninterrupted = prepared.modelToPath(samePath, 1.f, false);
    REQUIRE(afterRejected.size() == uninterrupted.size());
    for (std::size_t index = 0; index < afterRejected.size(); ++index) {
        REQUIRE(bits(afterRejected[index].x) == bits(uninterrupted[index].x));
        REQUIRE(bits(afterRejected[index].y) == bits(uninterrupted[index].y));
        REQUIRE(bits(afterRejected[index].shp) == bits(uninterrupted[index].shp));
    }

    path.resize(2048);
    REQUIRE_FALSE(PencilInteraction::appendPath(path, {}, {}, PencilInteraction::defaultSmoothing));
    REQUIRE(path.size() == 2048);
    PencilInteraction::appendEndpoint(path, { 0.7f, 0.4f });
    REQUIRE(path.size() == 2049);
    REQUIRE(path.back() == Vertex2(0.7f, 0.4f));
}
