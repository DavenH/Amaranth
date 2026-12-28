#include <cmath>
#include <memory>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/PresetFileReader.h>
#include <App/Doc/PresetJson.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

namespace {

struct MeshDeleter {
    void operator()(Mesh* mesh) const {
        mesh->destroy();
        delete mesh;
    }
};

using OwnedMesh = std::unique_ptr<Mesh, MeshDeleter>;

OwnedMesh makeGuide(float first, float last) {
    OwnedMesh mesh(new Mesh());
    mesh->setVersion(1.0);
    mesh->getVerts().push_back(new Vertex(first, 0.25f));
    mesh->getVerts().push_back(new Vertex(last, 0.75f));
    return mesh;
}

}

TEST_CASE("Guide mesh bootstrap is distinct from preset padding migration", "[guide-mesh][defaults]") {
    GuideCurveMesh::initialiseIfNeeded(nullptr);
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(nullptr));
    OwnedMesh mesh(new Mesh());
    mesh->setVersion(1.0);
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh.get()));
    REQUIRE(mesh->getNumVerts() == 0);
    REQUIRE(mesh->getVersion() == 1.0);

    GuideCurveMesh::initialiseIfNeeded(mesh.get());
    REQUIRE(mesh->getNumVerts() == 2);
    REQUIRE(mesh->getVerts()[0]->values[Vertex::Phase] == 0.05f);
    REQUIRE(mesh->getVerts()[1]->values[Vertex::Phase] == 1.f - 0.05f);
    for (const auto* vertex : mesh->getVerts()) {
        REQUIRE(vertex->values[Vertex::Amp] == 0.5f);
        REQUIRE(vertex->values[Vertex::Curve] == 1.f);
    }
    const auto originalVertices = mesh->getVerts();
    GuideCurveMesh::initialiseIfNeeded(mesh.get());
    REQUIRE(mesh->getVerts() == originalVertices);
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh.get()));
}

TEST_CASE("Guide padding remaps the unit domain without normalizing observed extrema", "[guide-mesh][migration]") {
    auto mesh = makeGuide(0.0f, 0.8f);
    const auto first = *mesh->getVerts()[0];
    const auto last = *mesh->getVerts()[1];
    REQUIRE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh.get()));
    REQUIRE(mesh->getVerts()[0]->values[Vertex::Phase] == 0.05f);
    REQUIRE(mesh->getVerts()[1]->values[Vertex::Phase]
            == Catch::Approx(0.05f + 0.8f * ((1.f - 0.05f) - 0.05f)).margin(0.0000001));
    REQUIRE(mesh->getVerts()[1]->values[Vertex::Phase] < 0.95f);
    REQUIRE(mesh->getVersion() == Constants::MeshFormatVersion);
    for (int dimension : { Vertex::Time, Vertex::Amp, Vertex::Curve, Vertex::Red, Vertex::Blue }) {
        REQUIRE(mesh->getVerts()[0]->values[dimension] == first.values[dimension]);
        REQUIRE(mesh->getVerts()[1]->values[dimension] == last.values[dimension]);
    }
    const auto migrated = mesh->writeJSON();
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh.get()));
    REQUIRE(juce::JSON::toString(mesh->writeJSON()) == juce::JSON::toString(migrated));
}

TEST_CASE("Guide padding retains geometric thresholds rather than using version gates", "[guide-mesh][migration]") {
    constexpr float lower = 0.05f * 0.75f;
    constexpr float upper = 1.f - 0.05f * 0.75f;
    auto padded = makeGuide(lower, upper);
    const auto before = padded->writeJSON();
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(padded.get()));
    REQUIRE(padded->getVersion() == 1.0);
    REQUIRE(juce::JSON::toString(padded->writeJSON()) == juce::JSON::toString(before));

    auto outsideLeft = makeGuide(std::nextafter(lower, 0.f), upper);
    auto outsideRight = makeGuide(lower, std::nextafter(upper, 1.f));
    outsideRight->setVersion(Constants::MeshFormatVersion);
    REQUIRE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(outsideLeft.get()));
    REQUIRE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(outsideRight.get()));
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(outsideLeft.get()));
    REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(outsideRight.get()));
}

TEST_CASE("Canonical Cello guide coordinates are not reinterpreted from version one", "[guide-mesh][preset]") {
    const auto path = juce::File(LIB_ROOT).getParentDirectory().getChildFile("cycle/content/presets/Cello.cyc");
    const auto root = PresetFileReader::read(path.getFullPathName(), static_cast<int>(0xc0dedbad));
    const auto preset = PresetJson::property(root, "preset");
    const auto library = PresetJson::property(preset, "meshLibrary");
    const auto groups = PresetJson::property(library, "groups");
    REQUIRE(groups.getArray() != nullptr);
    REQUIRE(groups.getArray()->size() > 3);
    const auto layers = PresetJson::property(groups.getArray()->getReference(3), "layers");
    REQUIRE(layers.getArray() != nullptr);
    REQUIRE(layers.getArray()->size() == 10);
    for (const auto& layer : *layers.getArray()) {
        OwnedMesh mesh(new Mesh());
        REQUIRE(mesh->readJSON(PresetJson::property(layer, "mesh")));
        REQUIRE(mesh->getVersion() == 1.0);
        const auto before = mesh->writeJSON();
        REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh.get()));
        REQUIRE(mesh->getVersion() == 1.0);
        REQUIRE(juce::JSON::toString(mesh->writeJSON()) == juce::JSON::toString(before));
    }
}
