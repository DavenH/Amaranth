#include <algorithm>
#include <array>
#include <memory>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/CurveTableLease.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>
#include <Util/Util.h>

namespace {

struct MeshDeleter {
    void operator()(Mesh* mesh) const {
        if (mesh != nullptr) {
            mesh->destroy();
            delete mesh;
        }
    }
};
using OwnedMesh = std::unique_ptr<Mesh, MeshDeleter>;
using Values = std::array<float, Vertex::numElements>;

OwnedMesh load(const char* name) {
    const auto file = juce::File(LIB_ROOT).getParentDirectory().getChildFile("cycle/content/mesh").getChildFile(name);
    REQUIRE(file.existsAsFile());
    OwnedMesh mesh(new Mesh());
    REQUIRE(Util::readXml(file, mesh.get(), "MeshPreset"));
    REQUIRE(mesh->getNumVerts() > 0);
    return mesh;
}

void requireOwnedTopology(Mesh& mesh) {
    const std::unordered_set<Vertex*> owned(mesh.getVerts().begin(), mesh.getVerts().end());
    REQUIRE(owned.size() == mesh.getVerts().size());
    for (auto* cube : mesh.getCubes()) {
        for (int index = 0; index < VertCube::numVerts; ++index) {
            auto* vertex = cube->getVertex(index);
            REQUIRE(owned.count(vertex) == 1);
            REQUIRE(vertex->isOwnedBy(cube));
        }
    }
    mesh.validate();
}

std::vector<float> samples(Buffer<float> values) {
    return { values.get(), values.get() + values.size() };
}

void configure(Rasterization::TrilinearMeshRasterizer& rasterizer, Mesh& mesh) {
    rasterizer.setMesh(&mesh);
    rasterizer.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
    rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    rasterizer.updateWaveform();
}

}

TEST_CASE("Twin transfers live endpoints for wrapped and padded real meshes while preserving the original window transform",
          "[mesh][twin][ownership][padding]") {
    struct Case {
        const char* name;
        float left;
        float right;
    };
    const Case cases[] {
        { "waveform/square.mesh", 0.f, 0.f },
        { "waveform/quad-saw.mesh", 0.f, 0.f },
        { "waveform/square.mesh", 0.125f, 0.125f },
        { "waveshaper/soft-knee.mesh", 0.125f, 0.125f },
        { "ir-modeller/two-spike.mesh", 0.0625f, 0.f },
        { "guide-curves/basic/vibrato.mesh", 0.05f, 0.05f }
    };
    for (const auto& test : cases) {
        CAPTURE(test.name, test.left, test.right);
        auto mesh = load(test.name);
        const auto originalVertices = mesh->getVerts();
        const auto originalCubes = mesh->getCubes();
        std::vector<Values> before;
        for (const auto* vertex : originalVertices) {
            Values values;
            std::copy(vertex->values, vertex->values + Vertex::numElements, values.begin());
            before.push_back(values);
        }
      #if AMARANTH_ENABLE_MESH_DIAGNOSTICS
        const auto copies = MeshOperationDiagnostics::counts();
      #endif
        mesh->twin(test.left, test.right);
        REQUIRE(mesh->getVerts().size() == originalVertices.size() * 2);
        REQUIRE(mesh->getCubes().size() == originalCubes.size() * 2);
        for (std::size_t index = 0; index < originalVertices.size(); ++index) {
            REQUIRE(mesh->getVerts()[index] == originalVertices[index]);
            const auto* copied = mesh->getVerts()[index + originalVertices.size()];
            REQUIRE(copied != originalVertices[index]);
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                const float value = before[index][static_cast<std::size_t>(dimension)];
                float first = value;
                float second = value;
                if (dimension == Vertex::Phase) {
                    if (value >= test.left && value <= 1.f - test.right) {
                        first = (value - test.left) * 0.5 + test.left;
                    }
                    if (value >= test.left && value < 1.f - test.right) {
                        const float halfWidth = (1.f - test.left - test.right) * 0.5f;
                        second = (value - test.left) * 0.5 + test.left + halfWidth;
                    }
                }
                REQUIRE(originalVertices[index]->values[dimension] == first);
                REQUIRE(copied->values[dimension] == second);
            }
        }
        for (std::size_t index = 0; index < originalCubes.size(); ++index) {
            REQUIRE(mesh->getCubes()[index] == originalCubes[index]);
            const auto* copied = mesh->getCubes()[index + originalCubes.size()];
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                REQUIRE(copied->guideCurveChans[dimension] == originalCubes[index]->guideCurveChans[dimension]);
                REQUIRE(copied->guideCurveGains[dimension] == originalCubes[index]->guideCurveGains[dimension]);
            }
        }
        requireOwnedTopology(*mesh);
      #if AMARANTH_ENABLE_MESH_DIAGNOSTICS
        REQUIRE(MeshOperationDiagnostics::counts().deepMeshCopies == copies.deepMeshCopies + 1);
      #endif
    }
}

TEST_CASE("Twin retains the mature interior waveform produced by two original affine halves",
          "[mesh][twin][rasterization][interior]") {
    CurveTableLease tables;
    auto actual = load("waveform/quad-saw.mesh");
    auto expected = load("waveform/quad-saw.mesh");
    auto second = load("waveform/quad-saw.mesh");
    for (const auto* vertex : actual->getVerts()) {
        REQUIRE(vertex->values[Vertex::Phase] > 0.f);
        REQUIRE(vertex->values[Vertex::Phase] < 1.f);
    }
    for (auto* vertex : expected->getVerts()) {
        vertex->values[Vertex::Phase] *= 0.5f;
    }
    for (auto* vertex : second->getVerts()) {
        vertex->values[Vertex::Phase] = vertex->values[Vertex::Phase] * 0.5f + 0.5f;
    }
    expected->getVerts().insert(expected->getVerts().end(), second->getVerts().begin(), second->getVerts().end());
    expected->getCubes().insert(expected->getCubes().end(), second->getCubes().begin(), second->getCubes().end());
    second->getVerts().clear();
    second->getCubes().clear();
    actual->twin(0.f, 0.f);
    requireOwnedTopology(*actual);
    requireOwnedTopology(*expected);
    Rasterization::TrilinearMeshRasterizer rendered;
    Rasterization::TrilinearMeshRasterizer reference;
    configure(rendered, *actual);
    configure(reference, *expected);
    const auto output = rendered.snapshotView();
    const auto original = reference.snapshotView();
    REQUIRE(output.isSampleable());
    REQUIRE(original.isSampleable());
    REQUIRE(output.zeroIndex() == original.zeroIndex());
    REQUIRE(output.oneIndex() == original.oneIndex());
    REQUIRE(samples(output.waveX()) == samples(original.waveX()));
    REQUIRE(samples(output.waveY()) == samples(original.waveY()));
}
