#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <thread>
#include <type_traits>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/ModulationModel.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>

#include "../CycleMeshDocument.h"

static_assert(!std::is_base_of_v<Component, CycleMeshDocument>);

namespace {
    constexpr int presetMagic = static_cast<int>(0xc0dedbad);

    void requireNoGui() {
      #if CYCLE_ENVELOPE_HEADLESS
        REQUIRE(MessageManager::getInstanceWithoutCreating() == nullptr);
      #endif
    }

    var section(const var& root, const char* key) {
        return PresetJson::property(PresetJson::property(root, "preset"), key);
    }

    File presetFile(const char* name) {
        return File(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
    }

    var preset(const char* name = "Cello.cyc") {
        const auto file = presetFile(name);
        REQUIRE(file.existsAsFile());
        return PresetFileReader::read(file.getFullPathName(), presetMagic);
    }

    var envelopeGroup(const var& root, const char* name) {
        return PresetJson::property(PresetJson::property(section(root, "envelopeProps"), "groups"), name);
    }

    struct Completion : CycleMeshDocument::Listener {
        void envelopesRestored() override {
            ++count;
            if (observe) {
                observe();
            }
        }
        int count {};
        std::function<void()> observe;
    };

    struct Boundary : Savable {
        void writeXML(XmlElement*) const override {}
        bool readXML(const XmlElement*) override { return false; }
        var writeJSON() const override { return PresetJson::toVar(PresetJson::object()); }
        bool readJSON(const var&) override {
            ++reads;
            observe();
            return true;
        }
        int reads {};
        std::function<void()> observe;
    };

    struct Fixture {
        explicit Fixture(bool registerBase = true) :
                constants (&repo)
            ,   watcher   (&repo)
            ,   library   (&repo)
            ,   document  (&repo)
            ,   owner     (&repo, library, document, currentGroup) {
            requireNoGui();
            constants.setConstant(Constants::DocMagicCode, presetMagic);
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            repo.addExternal(&library);
            repo.addExternal(&document);
            owner.attach();
            subscription = owner.subscribe(completion);
            if (registerBase) {
                document.registerSavable(&library);
            }
        }

        bool open(const var& root) {
            MemoryOutputStream compressed;
            {
                GZIPCompressorOutputStream compressor(&compressed, 5);
                REQUIRE(compressor.writeText(JSON::toString(root), false, false, nullptr));
            }
            MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
            return document.open(&input);
        }

        SingletonRepo repo;
        AppConstants constants;
        EditWatcher watcher;
        MeshLibrary library;
        Document document;
        int currentGroup { LayerGroups::GroupVolume };
        CycleMeshDocument owner;
        Completion completion;
        std::unique_ptr<CycleMeshDocument::Subscription> subscription;
    };

    void requireDefaults(MeshLibrary& library, int id) {
        auto& group = library.getLayerGroup(id);
        REQUIRE(group.size() == 1);
        REQUIRE(group.current == 0);
        REQUIRE(group.layers[0].mesh->getNumVerts() == 0);
        auto* props = library.getCurrentEnvProps(id);
        REQUIRE(props != nullptr);
        REQUIRE(props->active);
        REQUIRE(props->gain == 0.f);
        REQUIRE(props->pan.getCurrentValue() == 0.5f);
        REQUIRE(props->range == 0.5f);
        REQUIRE(props->scale == 1);
        REQUIRE_FALSE(props->tempoSync);
        REQUIRE_FALSE(props->dynamic);
        REQUIRE_FALSE(props->global);
        REQUIRE_FALSE(props->logarithmic);
    }

    struct TrackedMesh : EnvelopeMesh {
        explicit TrackedMesh(int& destroyed) : EnvelopeMesh("tracked"), destroyed(destroyed) {}
        ~TrackedMesh() override { ++destroyed; }
        int& destroyed;
    };

    struct TrackedProperties : MeshLibrary::EnvProps {
        explicit TrackedProperties(int& destroyed) : destroyed(destroyed) {}
        ~TrackedProperties() override { ++destroyed; }
        int& destroyed;
    };
}

TEST_CASE("Headless document endpoints retain ordered base replacement and original export identities",
          "[cycle][envelope-document][headless][ordering][persistence][complexity]") {
    requireNoGui();
    {
        Fixture fixture;
        Boundary boundary;
        fixture.document.bindSection(boundary, boundary, "checkpoint", "checkpoint");
        fixture.document.registerSavable(&boundary);
        fixture.document.registerSavable(&fixture.owner);
        fixture.document.bindSection(boundary, boundary, "checkpoint", "checkpoint");
        auto root = preset();
        PresetJson::property(root, "preset").getDynamicObject()->setProperty("checkpoint", boundary.writeJSON());
        envelopeGroup(root, "scratch").getDynamicObject()->setProperty("currentLayer", 2);
        boundary.observe = [&] {
            REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupScratch).size() == 3);
            REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 0);
            REQUIRE(fixture.completion.count == 0);
        };
        fixture.completion.observe = [&] {
            REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 2);
            bool unlocked = false;
            std::thread reader([&] {
                unlocked = fixture.library.getLock().tryEnter();
                if (unlocked) {
                    fixture.library.getLock().exit();
                }
            });
            reader.join();
            REQUIRE(unlocked);
        };
        const auto reads = Mesh::getJsonReadCount();
        const auto work = MeshOperationDiagnostics::counts();
        REQUIRE(fixture.open(root));
        REQUIRE(Mesh::getJsonReadCount() == reads + 29);
        REQUIRE(fixture.completion.count == 1);
        REQUIRE(boundary.reads == 1);
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == work.deepMeshCopies);
        REQUIRE(after.jsonWrites == work.jsonWrites);
        REQUIRE(after.xmlWrites == work.xmlWrites);
        REQUIRE(JSON::toString(fixture.document.exportSavableJSON("Envelope2D")) == JSON::toString(fixture.owner.writeJSON()));
        REQUIRE(JSON::toString(fixture.document.exportSavableJSON("MeshLibrary")) == JSON::toString(fixture.library.writeJSON()));
        const auto beforeSave = MeshOperationDiagnostics::counts();
        const auto exported = fixture.document.exportPresetJSON();
        if (MeshOperationDiagnostics::enabled()) {
            const auto saved = MeshOperationDiagnostics::counts();
            REQUIRE(saved.jsonWrites == beforeSave.jsonWrites + 29);
            REQUIRE(saved.deepMeshCopies == beforeSave.deepMeshCopies);
        }
        REQUIRE(JSON::toString(section(exported, "envelopeProps")) == JSON::toString(fixture.owner.writeJSON()));
        REQUIRE(JSON::toString(section(exported, "meshLibrary")) == JSON::toString(fixture.library.writeJSON()));
        fixture.document.unbindSection(boundary);
    }
    requireNoGui();
}

TEST_CASE("Repository auto registration keeps the new envelope endpoint in its insertion slot",
          "[cycle][envelope-document][headless][registration]") {
    Fixture fixture(false);
    fixture.repo.addExternal(&fixture.owner);
    fixture.repo.init();
    const auto reads = Mesh::getJsonReadCount();
    REQUIRE(fixture.open(preset()));
    REQUIRE(Mesh::getJsonReadCount() == reads + 29);
    REQUIRE(fixture.completion.count == 1);
    const auto exported = fixture.document.exportPresetJSON();
    const auto& fields = section(exported, "envelopeProps");
    REQUIRE(fields.isObject());
    const auto& properties = PresetJson::property(exported, "preset").getDynamicObject()->getProperties();
    REQUIRE(properties.getName(0) == Identifier("details"));
    REQUIRE(properties.getName(1) == Identifier("meshLibrary"));
    REQUIRE(properties.getName(2) == Identifier("envelopeProps"));
    requireNoGui();
}

TEST_CASE("Two direct envelope replacements do not visit or encode unrelated layer content",
          "[cycle][envelope-document][headless][complexity][sequence]") {
    for (int unrelated : { 0, 64 }) {
        INFO("unrelated time layers=" << unrelated);
        Fixture fixture;
        fixture.document.registerSavable(&fixture.owner);
        auto root = preset();
        REQUIRE(fixture.open(root));
        for (int index = 0; index < unrelated; ++index) {
            fixture.library.addLayer(LayerGroups::GroupTime);
        }
        auto* pitch = fixture.library.getCurrentEnvMesh(LayerGroups::GroupPitch);
        auto* time = fixture.library.getCurrentMesh(LayerGroups::GroupTime);
        auto sparse = PresetJson::object();
        auto groups = PresetJson::object();
        groups->setProperty("volume", envelopeGroup(root, "volume"));
        sparse->setProperty("groups", PresetJson::toVar(groups));
        const auto layers = PresetJson::property(envelopeGroup(root, "volume"), "layers");
        const auto mesh = PresetJson::property((*layers.getArray())[0], "mesh");
        const auto vertices = PresetJson::property(PresetJson::property(mesh, "mainMesh"), "vertices");
        REQUIRE_FALSE(vertices.getArray()->isEmpty());
        const int completed = fixture.completion.count;
        for (double amplitude : { 0.27, 0.73 }) {
            (*vertices.getArray())[0].getDynamicObject()->setProperty("amp", amplitude);
            const auto reads = Mesh::getJsonReadCount();
            const auto work = MeshOperationDiagnostics::counts();
            REQUIRE(fixture.owner.readJSON(PresetJson::toVar(sparse)));
            REQUIRE(Mesh::getJsonReadCount() == reads + 1);
            const auto after = MeshOperationDiagnostics::counts();
            REQUIRE(after.deepMeshCopies == work.deepMeshCopies);
            REQUIRE(after.jsonWrites == work.jsonWrites);
            REQUIRE(after.xmlWrites == work.xmlWrites);
            REQUIRE(fixture.library.getCurrentEnvMesh(LayerGroups::GroupVolume)->getVerts()[0]->values[Vertex::Amp]
                    == static_cast<float>(amplitude));
            REQUIRE(fixture.library.getCurrentEnvMesh(LayerGroups::GroupPitch) == pitch);
            REQUIRE(fixture.library.getCurrentMesh(LayerGroups::GroupTime) == time);
            REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupTime).size() == 1 + unrelated);
        }
        REQUIRE(fixture.completion.count == completed + 2);
    }
}

TEST_CASE("Envelope replacement distinguishes invalid absent sparse and fresh minimum-one state",
          "[cycle][envelope-document][headless][sparse][defaults]") {
    Fixture fixture;
    fixture.document.registerSavable(&fixture.owner);
    REQUIRE(fixture.open(preset()));
    auto* volume = fixture.library.getCurrentEnvMesh(LayerGroups::GroupVolume);
    auto* pitch = fixture.library.getCurrentEnvMesh(LayerGroups::GroupPitch);
    fixture.currentGroup = LayerGroups::GroupPitch;
    const int notifications = fixture.completion.count;
    for (const char* invalid : { "42", "{}", R"({"groups":[]})", R"({"currentGroup":0})" }) {
        REQUIRE_FALSE(fixture.owner.readJSON(JSON::parse(invalid)));
        REQUIRE(fixture.currentGroup == LayerGroups::GroupPitch);
        REQUIRE(fixture.completion.count == notifications);
        REQUIRE(fixture.library.getCurrentEnvMesh(LayerGroups::GroupVolume) == volume);
    }
    fixture.owner.readMissingJSON();
    REQUIRE(fixture.completion.count == notifications + 1);
    REQUIRE(fixture.owner.readJSON(JSON::parse(R"({"groups":{"volume":7}})")));
    REQUIRE(fixture.library.getCurrentEnvMesh(LayerGroups::GroupVolume) == volume);
    REQUIRE(fixture.currentGroup == LayerGroups::GroupPitch);

    fixture.library.setCurrentIndex(LayerGroups::GroupScratch, 2);
    const auto reads = Mesh::getJsonReadCount();
    REQUIRE(fixture.owner.readJSON(JSON::parse(R"({"groups":{"scratch":{"layers":[{},{}]}}})")));
    REQUIRE(Mesh::getJsonReadCount() == reads);
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 1);
    REQUIRE(fixture.library.getCurrentEnvMesh(LayerGroups::GroupPitch) == pitch);
    REQUIRE(fixture.owner.readJSON(JSON::parse(R"({"groups":{"volume":{},"pitch":{"layers":false},"scratch":{"layers":[]},"wavePitch":{"layers":[{}],"currentLayer":99}}})")));
    for (int id : CycleMeshDocument::groupIds) {
        requireDefaults(fixture.library, id);
    }
    REQUIRE(Mesh::getJsonReadCount() == reads);
    const auto malformed = JSON::parse(R"({"groups":{"volume":{"layers":[{"mesh":false,"properties":false}],"currentLayer":-5}},"currentGroup":999})");
    const auto sourceVolume = PresetJson::property(PresetJson::property(malformed, "groups"), "volume");
    const auto sourceLayers = PresetJson::property(sourceVolume, "layers");
    const auto rejectedLayer = JSON::toString((*sourceLayers.getArray())[0]);
    const int completed = fixture.completion.count;
    REQUIRE(fixture.owner.readJSON(malformed));
    REQUIRE(Mesh::getJsonReadCount() == reads);
    requireDefaults(fixture.library, LayerGroups::GroupVolume);
    const auto& layer = fixture.library.getCurrentLayer(LayerGroups::GroupVolume);
    REQUIRE(layer.mesh->getNumCubes() == 0);
    REQUIRE(layer.availability == MeshLibrary::Availability::Quarantined);
    REQUIRE_FALSE(layer.safeForGuidePreparation);
    REQUIRE(fixture.currentGroup == 999);
    REQUIRE(fixture.completion.count == completed + 1);
    const auto exportedVolume = PresetJson::property(PresetJson::property(fixture.owner.writeJSON(), "groups"), "volume");
    const auto exportedLayers = PresetJson::property(exportedVolume, "layers");
    REQUIRE(exportedLayers.getArray() != nullptr);
    REQUIRE(exportedLayers.getArray()->size() == 1);
    REQUIRE(JSON::toString((*exportedLayers.getArray())[0]) == rejectedLayer);
    requireNoGui();
}

TEST_CASE("Missing and invalid base sections retain direct-read index and selection fallbacks",
          "[cycle][envelope-document][headless][missing][sequence]") {
    Fixture fixture;
    fixture.document.registerSavable(&fixture.owner);
    REQUIRE(fixture.open(preset()));
    fixture.library.setCurrentIndex(LayerGroups::GroupScratch, 2);
    fixture.currentGroup = LayerGroups::GroupScratch;
    auto root = preset();
    auto* value = PresetJson::property(root, "preset").getDynamicObject();
    value->removeProperty("meshLibrary");
    value->removeProperty("envelopeProps");
    const int completed = fixture.completion.count;
    const auto reads = Mesh::getJsonReadCount();
    REQUIRE(fixture.open(root));
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 2);
    REQUIRE(fixture.currentGroup == LayerGroups::GroupScratch);
    REQUIRE(fixture.completion.count == completed + 1);
    value->setProperty("meshLibrary", JSON::parse(R"({"groups":false})"));
    value->setProperty("envelopeProps", JSON::parse(R"({"groups":{"scratch":{"layers":[{},{}]}}})"));
    REQUIRE(fixture.open(root));
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 1);
    REQUIRE(fixture.currentGroup == LayerGroups::GroupScratch);
    REQUIRE(Mesh::getJsonReadCount() == reads);
    const auto state = JSON::toString(fixture.owner.writeJSON());
    REQUIRE_FALSE(fixture.open(JSON::parse(R"({"preset":42})")));
    REQUIRE(JSON::toString(fixture.owner.writeJSON()) == state);
    REQUIRE(fixture.completion.count == completed + 2);
}

TEST_CASE("Direct XML releases replaced mesh and properties while migration retains its distinct fallback",
          "[cycle][envelope-document][headless][xml][lifetime]") {
    int meshesDestroyed = 0;
    int propertiesDestroyed = 0;
    Fixture fixture;
    fixture.document.registerSavable(&fixture.owner);
    REQUIRE(fixture.open(preset()));
    auto& layer = fixture.library.getLayer(LayerGroups::GroupVolume, 0);
    auto mesh = std::make_unique<TrackedMesh>(meshesDestroyed);
    auto properties = std::make_unique<TrackedProperties>(propertiesDestroyed);
    REQUIRE(mesh->readJSON(layer.mesh->writeJSON()));
    REQUIRE(properties->readJSON(layer.props->writeJSON()));
    fixture.library.destroyLayer(layer, false);
    layer = { mesh.release(), properties.release() };
    XmlElement xml("Preset");
    fixture.owner.writeXML(&xml);
    auto* source = xml.getChildByName("EnvelopeProps");
    source->removeAttribute("currentEnvGroup");
    source->setAttribute("scratchCurrentIndex", 999);
    source->getChildByName("VolumeProps")->setAttribute("gain", 0.123456789012345);
    fixture.currentGroup = LayerGroups::GroupPitch;
    REQUIRE(fixture.owner.readXML(&xml));
    REQUIRE(meshesDestroyed == 1);
    REQUIRE(propertiesDestroyed == 1);
    REQUIRE(fixture.currentGroup == LayerGroups::GroupPitch);
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 2);
    const auto migrated = PresetMigrator::migrateXmlToCurrentJson(&xml, fixture.document.getDetails());
    const auto migratedLayers = PresetJson::property(envelopeGroup(migrated, "volume"), "layers");
    REQUIRE(PresetJson::doubleProperty(PresetJson::property((*migratedLayers.getArray())[0], "properties"), "gain")
            == 0.123456789012345);
    REQUIRE(fixture.owner.readJSON(section(migrated, "envelopeProps")));
    REQUIRE(fixture.currentGroup == LayerGroups::GroupVolume);
    XmlElement missing("Preset");
    const int completed = fixture.completion.count;
    REQUIRE_FALSE(fixture.owner.readXML(&missing));
    REQUIRE(fixture.completion.count == completed);
    auto empty = XmlDocument::parse(R"(<Preset><EnvelopeProps/></Preset>)");
    REQUIRE(fixture.owner.readXML(empty.get()));
    for (int id : CycleMeshDocument::groupIds) {
        requireDefaults(fixture.library, id);
    }
}

TEST_CASE("Legacy XML join retains real scratch geometry cardinality ordered aliases and absent properties",
          "[cycle][envelope-document][headless][migration][legacy]") {
    Fixture fixture;
    std::unique_ptr<InputStream> stream(presetFile("Epiano2.cyc").createInputStream());
    DocumentDetails details;
    REQUIRE(PresetFileReader::readHeader(stream.get(), details, presetMagic));
    GZIPDecompressorInputStream decompressed(stream.get(), false);
    const auto xml = XmlDocument::parse(decompressed.readEntireStreamAsString());
    REQUIRE(xml != nullptr);
    auto* properties = xml->getChildByName("EnvelopeProps");
    REQUIRE(properties != nullptr);
    auto* scratch = properties->getChildByName("ScratchProps");
    REQUIRE(scratch != nullptr);
    scratch->setAttribute("sync", true);
    scratch->setAttribute("tempo-sync", false);
    scratch->setAttribute("log", true);
    scratch->setAttribute("logarithmic", false);
    scratch->setAttribute("active", false);
    scratch->setAttribute("scale", 8);
    properties->addChildElement(new XmlElement(*scratch));
    properties->setAttribute("scratchCurrentIndex", 99);
    const auto root = PresetMigrator::migrateXmlToCurrentJson(xml.get(), details);
    const auto layers = PresetJson::property(envelopeGroup(root, "scratch"), "layers");
    REQUIRE(layers.getArray()->size() == 4);
    const auto first = PresetJson::property((*layers.getArray())[0], "properties");
    REQUIRE(PresetJson::boolProperty(first, "tempoSync"));
    REQUIRE(PresetJson::boolProperty(first, "logarithmic"));
    REQUIRE_FALSE(PresetJson::boolProperty(first, "active"));
    REQUIRE(PresetJson::intProperty(first, "scale") == 8);
    const auto geometry = PresetJson::property((*layers.getArray())[0], "mesh");
    REQUIRE(PresetJson::property(PresetJson::property(geometry, "mainMesh"), "vertices").getArray()->size() > 0);
    REQUIRE(PresetJson::property(envelopeGroup(root, "wavePitch"), "layers").getArray()->size() == 1);
    fixture.document.registerSavable(&fixture.owner);
    REQUIRE(fixture.open(root));
    REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupScratch).size() == 4);
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 3);
    REQUIRE(fixture.library.getEnvMesh(LayerGroups::GroupScratch, 0)->getNumVerts() > 0);
    REQUIRE_FALSE(fixture.library.getEnvProps(LayerGroups::GroupScratch, 0)->active);
}

TEST_CASE("Completion subscriptions detach in either lifetime order and restore the library endpoint",
          "[cycle][envelope-document][headless][lifetime]") {
    Fixture fixture;
    fixture.document.registerSavable(&fixture.owner);
    REQUIRE(fixture.open(preset()));
    Completion transient;
    auto subscription = fixture.owner.subscribe(transient);
    fixture.owner.readMissingJSON();
    REQUIRE(transient.count == 1);
    subscription.reset();
    fixture.owner.readMissingJSON();
    REQUIRE(transient.count == 1);
    fixture.owner.detach();
    REQUIRE(fixture.document.exportSavableJSON("Envelope2D").isVoid());
    REQUIRE(JSON::toString(fixture.document.exportSavableJSON("MeshLibrary")) == JSON::toString(fixture.library.writeJSON()));
    fixture.owner.detach();
    Completion surviving;
    std::unique_ptr<CycleMeshDocument::Subscription> survivingSubscription;
    {
        Fixture temporary;
        survivingSubscription = temporary.owner.subscribe(surviving);
        temporary.owner.readMissingJSON();
        REQUIRE(surviving.count == 1);
    }
    survivingSubscription.reset();
    REQUIRE(surviving.count == 1);
    requireNoGui();
}
