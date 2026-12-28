#include <catch2/catch_test_macros.hpp>

#include "../VoiceEnvelopeInputs.h"

TEST_CASE("Voice envelope reuse follows live mesh edits and note routing", "[voice][envelope]") {
    EnvelopeMesh mesh("Voice envelope");
    auto* cube = new VertCube(&mesh);
    mesh.addCube(cube);
    VoiceEnvelopeInputs inputs;
    inputs.prepare(&mesh);
    MorphPosition position(0.f, 0.5f, 0.5f);

    CHECK_FALSE(inputs.update(mesh, position));
    CHECK(inputs.update(mesh, position));
    position.red.setValueDirect(0.75f);
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK(inputs.update(mesh, position));

    cube->getVertex(7)->values[Vertex::Curve] = 0.375f;
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK(inputs.update(mesh, position));
    mesh.loopCubes.insert(cube);
    CHECK_FALSE(inputs.update(mesh, position));
    mesh.sustainCubes.insert(cube);
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK(inputs.update(mesh, position));

    cube->guideCurveAt(Vertex::Time) = 0;
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK_FALSE(inputs.update(mesh, position));
    cube->guideCurveAt(Vertex::Time) = -1;
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK(inputs.update(mesh, position));
    inputs.invalidate();
    CHECK_FALSE(inputs.update(mesh, position));
    mesh.addCube(new VertCube(&mesh));
    CHECK_FALSE(inputs.update(mesh, position));
    CHECK_FALSE(inputs.update(mesh, position));
    mesh.destroy();
}
