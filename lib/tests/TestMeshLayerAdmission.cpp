#include <limits>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/EnvelopeDocumentCodec.h>
#include <App/Doc/MeshLayerCodec.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>

namespace {
    using MissingMesh = MeshLayerCodec::MissingMesh;
    using Availability = MeshLibrary::Availability;

    juce::var layerJSON(int meshType = MeshLibrary::TypeMesh, bool withCube = true) {
        MeshLibrary factory(nullptr);
        auto layer = factory.instantiateLayer(nullptr, meshType);
        if (withCube) {
            layer.mesh->addCube(new VertCube(layer.mesh));
        }
        auto result = PresetJson::object();
        result->setProperty("mesh", layer.mesh->writeJSON());
        factory.destroyLayer(layer, false);
        return PresetJson::toVar(result);
    }

    juce::var groupJSON(int meshType, const juce::Array<juce::var>& layers) {
        auto group = PresetJson::object();
        group->setProperty("meshType", meshType);
        group->setProperty("layers", juce::var(layers));
        return PresetJson::toVar(group);
    }

    juce::var libraryJSON(const juce::Array<juce::var>& groups) {
        auto result = PresetJson::object();
        result->setProperty("groups", juce::var(groups));
        return PresetJson::toVar(result);
    }

    juce::var meshIn(const juce::var& layer) {
        return PresetJson::property(layer, "mesh");
    }

    juce::var firstCube(const juce::var& layer) {
        return PresetJson::property(meshIn(layer), "cubes").getArray()->getReference(0);
    }

    juce::var firstVertex(const juce::var& layer) {
        return PresetJson::property(meshIn(layer), "vertices").getArray()->getReference(0);
    }

    void requireAdmitted(const MeshLayerCodec::Inspection& result) {
        REQUIRE(result.decoded);
        REQUIRE(result.topologyComplete);
        REQUIRE(result.guideReferencesValid);
        REQUIRE(result.safeForGuidePreparation);
    }

    void requireRetained(MeshLibrary& library, const juce::var& layer) {
        REQUIRE(library.readJSON(libraryJSON({ groupJSON(MeshLibrary::TypeMesh, { layer }) })));
        REQUIRE(library.getLayer(0, 0).availability == Availability::Quarantined);
        const auto saved = MeshLayerCodec::writeJSON(library.getLayerGroup(0));
        REQUIRE(juce::JSON::toString(saved.getArray()->getReference(0)) == juce::JSON::toString(layer));
    }

    struct Notifications : MeshLibrary::Listener {
        void layerGroupAdded(int) override { ++count; }
        void effectiveMeshChanged(int, Mesh*) override { ++count; }
        int count {};
    };
}

TEST_CASE("Shared mesh inspection probes the typed reader without publishing or changing the factory",
          "[mesh-admission][inspection][lifetime]") {
    MeshLibrary factory(nullptr);
    REQUIRE(factory.readJSON(libraryJSON({ groupJSON(MeshLibrary::TypeMesh, { layerJSON() }) })));
    auto* durable = factory.getMesh(0, 0);
    const auto generation = factory.getLoadGeneration();
    Notifications notifications;
    const auto subscription = factory.subscribe(notifications);
    for (int type : { MeshLibrary::TypeMesh, MeshLibrary::TypeMesh2D, MeshLibrary::TypeEnvelope }) {
        const auto reads = Mesh::getJsonReadCount();
        requireAdmitted(MeshLayerCodec::inspectJSON(factory, type, layerJSON(type), MissingMesh::Read));
        REQUIRE(Mesh::getJsonReadCount() == reads + 1);
        REQUIRE(factory.getMesh(0, 0) == durable);
        REQUIRE(factory.getLoadGeneration() == generation);
        REQUIRE(factory.getNumGroups() == 1);
        REQUIRE(notifications.count == 0);
    }
    const auto reads = Mesh::getJsonReadCount();
    for (int type : { -1, 3, 256 }) {
        const auto result = MeshLayerCodec::inspectJSON(factory, type, layerJSON(), MissingMesh::Read);
        REQUIRE_FALSE(result.decoded);
        REQUIRE_FALSE(result.topologyComplete);
    }
    REQUIRE(Mesh::getJsonReadCount() == reads);
}

TEST_CASE("Malformed mesh structures are shared load quarantines rather than fabricated empty meshes",
          "[mesh-admission][shape][persistence]") {
    MeshLibrary factory(nullptr);
    for (int defect = 0; defect < 9; ++defect) {
        CAPTURE(defect);
        auto layer = layerJSON();
        auto mesh = meshIn(layer);
        switch (defect) {
            case 0:
                layer = 12;
                break;
            case 1:
                mesh.getDynamicObject()->setProperty("vertices", 12);
                break;
            case 2:
                PresetJson::property(mesh, "vertices").getArray()->set(0, 12);
                break;
            case 3:
                PresetJson::property(mesh, "cubes").getArray()->set(0, 12);
                break;
            case 4:
                mesh.getDynamicObject()->removeProperty("cubes");
                break;
            case 5:
                firstCube(layer).getDynamicObject()->setProperty("vertexIds", PresetJson::array());
                break;
            case 6:
                firstCube(layer).getDynamicObject()->setProperty("guides", 12);
                break;
            case 7:
                firstCube(layer).getDynamicObject()->setProperty("gains", 12);
                break;
            case 8:
                PresetJson::property(firstCube(layer), "vertexIds").getArray()->set(0, "damaged");
                break;
        }
        const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read);
        REQUIRE_FALSE(inspected.decoded);
        REQUIRE_FALSE(inspected.topologyComplete);
        REQUIRE_FALSE(inspected.safeForGuidePreparation);
        requireRetained(factory, layer);
        REQUIRE(factory.getMesh(0, 0)->getNumVerts() == 0);
        juce::XmlElement xml("Layer");
        REQUIRE_THROWS(MeshLayerCodec::writeXML(factory.getLayer(0, 0), xml));
    }
}

TEST_CASE("Topology admission uses the decoder's actual accepted cube count",
          "[mesh-admission][topology]") {
    MeshLibrary factory(nullptr);
    for (int defect = 0; defect < 3; ++defect) {
        CAPTURE(defect);
        auto layer = layerJSON();
        const auto ids = PresetJson::property(firstCube(layer), "vertexIds");
        if (defect == 0) {
            ids.getArray()->set(0, 999);
        } else if (defect == 1) {
            ids.getArray()->set(0, ids.getArray()->getReference(1));
        } else {
            firstVertex(layer).getDynamicObject()->setProperty("id", 1);
        }
        const auto reads = Mesh::getJsonReadCount();
        const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read);
        REQUIRE(Mesh::getJsonReadCount() == reads + 1);
        REQUIRE(inspected.decoded);
        REQUIRE_FALSE(inspected.topologyComplete);
        REQUIRE_FALSE(inspected.safeForGuidePreparation);
        requireRetained(factory, layer);
        REQUIRE(factory.getMesh(0, 0)->getNumCubes() == 0);
        REQUIRE(factory.getMesh(0, 0)->getNumVerts() == 8);
    }
}

TEST_CASE("Mesh admission rejects nonnumeric nonfinite and float overflow coordinates before conversion",
          "[mesh-admission][numeric]") {
    MeshLibrary factory(nullptr);
    const juce::var rejected[] {
        "damaged", true, 1e100, -1e100,
        std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN()
    };
    for (const char* key : { "time", "key", "mod", "phase", "amp", "weight" }) {
        for (const auto& value : rejected) {
            CAPTURE(key, value.toString());
            auto layer = layerJSON();
            firstVertex(layer).getDynamicObject()->setProperty(key, value);
            const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read);
            REQUIRE_FALSE(inspected.decoded);
            REQUIRE_FALSE(inspected.safeForGuidePreparation);
            requireRetained(factory, layer);
            REQUIRE(factory.getMesh(0, 0)->getNumVerts() == 0);
        }
    }
    for (const double value : { static_cast<double>(std::numeric_limits<float>::lowest()),
                               static_cast<double>(std::numeric_limits<float>::max()), -0.25, 1.25 }) {
        auto layer = layerJSON();
        firstVertex(layer).getDynamicObject()->setProperty("amp", value);
        requireAdmitted(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read));
        REQUIRE(factory.readJSON(libraryJSON({ groupJSON(MeshLibrary::TypeMesh, { layer }) })));
        REQUIRE(factory.getMesh(0, 0)->getVerts().front()->values[Vertex::Amp] == static_cast<float>(value));
    }
    auto layer = layerJSON();
    PresetJson::property(firstCube(layer), "gains").getDynamicObject()->setProperty("phase", 1e100);
    REQUIRE_FALSE(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read).decoded);
    layer = layerJSON();
    meshIn(layer).getDynamicObject()->setProperty("version", 1e100);
    REQUIRE_FALSE(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read).decoded);
}

TEST_CASE("Raw guide channels cannot narrow damaged or wrapping references into valid slots",
          "[mesh-admission][guides][narrowing][persistence]") {
    MeshLibrary factory(nullptr);
    const juce::var rejected[] { "damaged", 256, -2, true, 0.0, std::numeric_limits<juce::int64>::max() };
    for (const char* key : { "time", "key", "mod", "phase", "amp", "curve" }) {
        for (const auto& value : rejected) {
            CAPTURE(key, value.toString());
            auto layer = layerJSON();
            PresetJson::property(firstCube(layer), "guides").getDynamicObject()->setProperty(key, value);
            const auto original = juce::JSON::toString(layer);
            const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read);
            REQUIRE(inspected.decoded);
            REQUIRE(inspected.topologyComplete);
            REQUIRE_FALSE(inspected.guideReferencesValid);
            REQUIRE_FALSE(inspected.safeForGuidePreparation);
            REQUIRE(juce::JSON::toString(layer) == original);
            requireRetained(factory, layer);
            const auto* cube = factory.getMesh(0, 0)->getCubes().front();
            for (const auto channel : cube->guideCurveChans) {
                REQUIRE(channel == -1);
            }
            REQUIRE(juce::JSON::toString(layer) == original);
        }
    }
    for (int reference : { -1, 0, static_cast<int>(std::numeric_limits<char>::max()) }) {
        auto layer = layerJSON();
        PresetJson::property(firstCube(layer), "guides").getDynamicObject()->setProperty("phase", reference);
        requireAdmitted(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh, layer, MissingMesh::Read));
    }
    auto mixed = layerJSON();
    const auto guides = PresetJson::property(firstCube(mixed), "guides");
    guides.getDynamicObject()->setProperty("phase", 7);
    guides.getDynamicObject()->setProperty("amp", 256);
    requireRetained(factory, mixed);
    REQUIRE(factory.getMesh(0, 0)->getCubes().front()->guideCurveAt(Vertex::Phase) == 7);
    REQUIRE(factory.getMesh(0, 0)->getCubes().front()->guideCurveAt(Vertex::Amp) == -1);
}

TEST_CASE("Rejected mesh input remains detached from caller and exported object mutation",
          "[mesh-admission][quarantine][persistence][ownership]") {
    MeshLibrary library(nullptr);
    auto rejected = layerJSON();
    meshIn(rejected).getDynamicObject()->setProperty("vertices", 12);
    const auto original = juce::JSON::toString(rejected);
    requireRetained(library, rejected);
    meshIn(rejected).getDynamicObject()->setProperty("vertices", PresetJson::array());
    auto saved = MeshLayerCodec::writeJSON(library.getLayerGroup(0));
    REQUIRE(juce::JSON::toString(saved.getArray()->getReference(0)) == original);
    meshIn(saved.getArray()->getReference(0)).getDynamicObject()->setProperty("vertices", PresetJson::array());
    saved = MeshLayerCodec::writeJSON(library.getLayerGroup(0));
    REQUIRE(juce::JSON::toString(saved.getArray()->getReference(0)) == original);
}

TEST_CASE("Empty guide meshes and retained defaults are distinct from missing mesh quarantines",
          "[mesh-admission][empty][defaults]") {
    MeshLibrary factory(nullptr);
    const auto empty = layerJSON(MeshLibrary::TypeMesh2D, false);
    requireAdmitted(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh2D, empty, MissingMesh::Read));
    const auto missing = PresetJson::toVar(PresetJson::object());
    REQUIRE_FALSE(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh2D, missing, MissingMesh::Read).decoded);
    const auto reads = Mesh::getJsonReadCount();
    requireAdmitted(MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeEnvelope, missing, MissingMesh::RetainDefault));
    REQUIRE(Mesh::getJsonReadCount() == reads);
    for (const char* key : { "phase", "amp", "weight" }) {
        auto incomplete = layerJSON();
        firstVertex(incomplete).getDynamicObject()->removeProperty(key);
        const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeMesh2D, incomplete, MissingMesh::Read);
        REQUIRE(inspected.decoded);
        REQUIRE(inspected.topologyComplete);
        REQUIRE_FALSE(inspected.safeForGuidePreparation);
        MeshLibrary::GroupBindings bindings;
        bindings.guideCurve = 0;
        factory.setGroupBindings(bindings);
        requireRetained(factory, incomplete);
    }
}

TEST_CASE("Optional missing meshes share admitted factory defaults and canonical JSON and XML output",
          "[mesh-admission][missing-policy][defaults][persistence]") {
    for (int meshType : { MeshLibrary::TypeMesh, MeshLibrary::TypeMesh2D, MeshLibrary::TypeEnvelope }) {
        for (bool explicitNull : { false, true }) {
            CAPTURE(meshType, explicitNull);
            auto object = PresetJson::object();
            if (explicitNull) {
                object->setProperty("mesh", juce::var());
            }
            const auto missing = PresetJson::toVar(object);
            MeshLibrary library(nullptr);
            MeshLibrary::GroupBindings bindings;
            bindings.guideCurve = 1;
            library.setGroupBindings(bindings);
            const auto reads = Mesh::getJsonReadCount();
            requireAdmitted(MeshLayerCodec::inspectJSON(library, meshType, missing,
                    MeshLayerCodec::missingMeshPolicy(false)));
            REQUIRE_FALSE(MeshLayerCodec::inspectJSON(library, meshType, missing,
                    MeshLayerCodec::missingMeshPolicy(true)).decoded);
            REQUIRE(library.readJSON(libraryJSON({ groupJSON(meshType, { missing }), groupJSON(meshType, { missing }) })));
            REQUIRE(Mesh::getJsonReadCount() == reads);
            const auto& optional = library.getLayer(0, 0);
            REQUIRE(optional.availability == Availability::Available);
            REQUIRE(optional.mesh->getNumVerts() == 0);
            REQUIRE(optional.mesh->getNumCubes() == 0);
            REQUIRE(library.getLayer(1, 0).availability == Availability::Quarantined);
            MeshLibrary expected(nullptr);
            REQUIRE(expected.readJSON(libraryJSON({ groupJSON(meshType, { layerJSON(meshType, false) }) })));
            const auto normalized = MeshLayerCodec::writeJSON(library.getLayerGroup(0));
            REQUIRE(juce::JSON::toString(normalized)
                    == juce::JSON::toString(MeshLayerCodec::writeJSON(expected.getLayerGroup(0))));
            REQUIRE(meshIn(normalized.getArray()->getReference(0)).getDynamicObject() != nullptr);
            juce::XmlElement actualXML("Layer");
            juce::XmlElement expectedXML("Layer");
            MeshLayerCodec::writeXML(optional, actualXML);
            MeshLayerCodec::writeXML(expected.getLayer(0, 0), expectedXML);
            REQUIRE(actualXML.toString() == expectedXML.toString());
            const auto rejected = MeshLayerCodec::writeJSON(library.getLayerGroup(1));
            REQUIRE(juce::JSON::toString(rejected.getArray()->getReference(0)) == juce::JSON::toString(missing));
            REQUIRE_THROWS(MeshLayerCodec::writeXML(library.getLayer(1, 0), actualXML));
            MeshLibrary reloaded(nullptr);
            reloaded.setGroupBindings(bindings);
            REQUIRE(reloaded.readJSON(library.writeJSON()));
            REQUIRE(juce::JSON::toString(MeshLayerCodec::writeJSON(reloaded.getLayerGroup(0)))
                    == juce::JSON::toString(normalized));
            REQUIRE(reloaded.getLayer(0, 0).availability == Availability::Available);
            REQUIRE(reloaded.getLayer(1, 0).availability == Availability::Quarantined);
        }
    }
}

TEST_CASE("Envelope inspection owns named traversal and preserves sparse minimum-one defaults",
          "[mesh-admission][envelope][sparse][defaults]") {
    MeshLibrary factory(nullptr);
    const auto envelope = layerJSON(MeshLibrary::TypeEnvelope);
    const auto group = groupJSON(MeshLibrary::TypeEnvelope, { envelope });
    REQUIRE(factory.readJSON(libraryJSON({ group, group, group, group })));
    const EnvelopeDocumentCodec::GroupIds ids { 0, 1, 2, 3 };
    auto* retainedPitch = factory.getMesh(1, 0);
    const auto generation = factory.getLoadGeneration();
    const auto reads = Mesh::getJsonReadCount();
    requireAdmitted(EnvelopeDocumentCodec::inspectJSON(factory, {}));
    const auto sparse = juce::JSON::parse(R"({"groups":{"volume":7,"scratch":{"layers":[{},{}]},"wavePitch":{"layers":false}}})");
    requireAdmitted(EnvelopeDocumentCodec::inspectJSON(factory, sparse));
    REQUIRE(Mesh::getJsonReadCount() == reads);
    int currentGroup = 1;
    REQUIRE(EnvelopeDocumentCodec::readJSON(factory, ids, currentGroup, sparse));
    REQUIRE(factory.getMesh(1, 0) == retainedPitch);
    REQUIRE(factory.getLayerGroup(2).size() == 2);
    REQUIRE(factory.getLayerGroup(3).size() == 1);
    REQUIRE(factory.getMesh(2, 0)->getNumVerts() == 0);
    REQUIRE(factory.getLoadGeneration() == generation);
    REQUIRE(Mesh::getJsonReadCount() == reads);

    auto groups = PresetJson::object();
    for (const char* key : { "volume", "pitch", "scratch", "wavePitch" }) {
        groups->setProperty(key, group.clone());
    }
    auto section = PresetJson::object();
    section->setProperty("groups", PresetJson::toVar(groups));
    requireAdmitted(EnvelopeDocumentCodec::inspectJSON(factory, PresetJson::toVar(section)));
    REQUIRE(Mesh::getJsonReadCount() == reads + 4);
    const auto last = PresetJson::property(PresetJson::property(PresetJson::toVar(groups), "wavePitch"), "layers");
    const auto main = PresetJson::property(meshIn(last.getArray()->getReference(0)), "mainMesh");
    const auto cubes = PresetJson::property(main, "cubes");
    PresetJson::property(cubes.getArray()->getReference(0), "vertexIds").getArray()->set(0, 999);
    const auto damaged = EnvelopeDocumentCodec::inspectJSON(factory, PresetJson::toVar(section));
    REQUIRE(damaged.decoded);
    REQUIRE_FALSE(damaged.topologyComplete);
    REQUIRE(factory.getMesh(1, 0) == retainedPitch);
    REQUIRE_FALSE(EnvelopeDocumentCodec::inspectJSON(factory, juce::JSON::parse(R"({"groups":[]})")).decoded);

    const auto vertices = PresetJson::property(main, "vertices");
    vertices.getArray()->getReference(0).getDynamicObject()->setProperty("amp", 1e100);
    REQUIRE_FALSE(EnvelopeDocumentCodec::inspectJSON(factory, PresetJson::toVar(section)).decoded);
    vertices.getArray()->getReference(0).getDynamicObject()->setProperty("amp", 0.5);
    PresetJson::property(cubes.getArray()->getReference(0), "vertexIds").getArray()->set(0, 0);
    PresetJson::property(cubes.getArray()->getReference(0), "guides").getDynamicObject()->setProperty("amp", 256);
    const auto invalidReference = EnvelopeDocumentCodec::inspectJSON(factory, PresetJson::toVar(section));
    REQUIRE(invalidReference.decoded);
    REQUIRE(invalidReference.topologyComplete);
    REQUIRE_FALSE(invalidReference.guideReferencesValid);
}
