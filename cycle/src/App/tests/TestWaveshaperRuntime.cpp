#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <thread>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetFileReader.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Curve.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "../../Audio/Effects/WaveShaper.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Util/CycleEnums.h"

namespace {
    using juce::String;
    using juce::var;
    constexpr int blockSize = 256;

    struct CurveScope {
        CurveScope() : ownsTable(Curve::table == nullptr) {
            if (ownsTable) {
                Curve::calcTable();
            }
        }

        ~CurveScope() {
            if (ownsTable) {
                Curve::deleteTable();
            }
        }

        bool ownsTable;
    };

    struct OwnedMesh : Mesh {
        ~OwnedMesh() override { destroy(); }
    };

    struct HeadlessWaveshaper {
        HeadlessWaveshaper() {
            effect.prepare(8192, 4096, 0.125f);
            effect.setMeshAndUpdate(&mesh);
        }

        void useDefaultInputMesh() {
            // Independent input geometry; the original default and output are frozen in the oracle.
            for (float value : { 0.0625f, 0.125f, 0.875f, 0.9375f }) {
                auto* vertex = new Vertex(value, value);
                vertex->setMaxSharpness();
                mesh.addVertex(vertex);
            }
            effect.setMeshAndUpdate(&mesh);
        }

        CurveScope curves;
        OwnedMesh mesh;
        Waveshaper effect { nullptr };
    };

    var oracle() {
        const char* path = std::getenv("AMARANTH_WAVESHAPER_REFERENCE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_WAVESHAPER_REFERENCE to the independent original Waveshaper artifact");
        }
        const var proof = juce::JSON::parse(juce::File(String::fromUTF8(path)));
        REQUIRE(proof.getDynamicObject() != nullptr);
        return proof;
    }

    void requireSamples(Buffer<float> actual, const var& expected) {
        REQUIRE(expected.getArray() != nullptr);
        REQUIRE(actual.size() == expected.getArray()->size());
        REQUIRE(std::isfinite(actual.normL2()));
        for (int index = 0; index < actual.size(); ++index) {
            REQUIRE(actual[index] == float(double(expected.getArray()->getReference(index))));
        }
    }

    void requireRasterizer(Waveshaper& effect, const var& expected) {
        const auto snapshot = effect.renderProduct();
        requireSamples(snapshot.waveX(), PresetJson::property(expected, "waveX"));
        requireSamples(snapshot.waveY(), PresetJson::property(expected, "waveY"));
        REQUIRE(snapshot.isSampleable() == PresetJson::boolProperty(expected, "sampleable"));
        REQUIRE(snapshot.paddingSize() == PresetJson::intProperty(expected, "padding"));
        const var intercepts = PresetJson::property(expected, "intercepts");
        REQUIRE(intercepts.getArray() != nullptr);
        REQUIRE(snapshot.intercepts().size() == static_cast<size_t>(intercepts.getArray()->size()));
        for (int index = 0; index < intercepts.getArray()->size(); ++index) {
            const auto& values = *intercepts.getArray()->getReference(index).getArray();
            const auto& intercept = snapshot.intercepts()[static_cast<size_t>(index)];
            REQUIRE(intercept.x == float(double(values[0])));
            REQUIRE(intercept.y == float(double(values[1])));
            REQUIRE(intercept.shp == float(double(values[2])));
        }
    }

    void requirePhase(Waveshaper& effect, const var& proof, const String& name, bool settle = true) {
        INFO("headless Waveshaper phase=" << name.toStdString());
        const var phase = PresetJson::property(proof, name);
        REQUIRE(phase.getDynamicObject() != nullptr);
        REQUIRE(juce::JSON::toString(effect.parameters().writeJSON())
                == juce::JSON::toString(PresetJson::property(phase, "state")));
        juce::XmlElement xml("Effects");
        effect.parameters().writeXML(&xml);
        REQUIRE(xml.toString() == PresetJson::stringProperty(phase, "xml"));
        REQUIRE(effect.getOversampleFactor() == PresetJson::intProperty(phase, "factor"));
        REQUIRE(effect.getLatencySamples() == PresetJson::intProperty(phase, "latency"));
        ScopedAlloc<float> transfer(Waveshaper::tableResolution);
        transfer.ramp();
        for (float& value : transfer) {
            effect.linInterpTable(value);
        }
        requireSamples(transfer, PresetJson::property(phase, "transfer"));
        requireRasterizer(effect, PresetJson::property(phase, "rasterizer"));
        ScopedAlloc<float> edges(10);
        float probes[] { -1.f, 0.f, 0.00001f, 0.25f, 0.49999f, 0.5f, 0.50001f, 0.75f, 1.f, 2.f };
        Buffer<float>(probes, 10).copyTo(edges);
        for (float& value : edges) {
            effect.linInterpTable(value);
        }
        requireSamples(edges, PresetJson::property(phase, "edges"));
        if (settle) {
            effect.updateParametersToTarget();
        }
        juce::AudioSampleBuffer audio(2, blockSize);
        const var blocks = PresetJson::property(phase, "audio");
        REQUIRE(blocks.getArray() != nullptr);
        REQUIRE(blocks.getArray()->size() == 8);
        for (int block = 0; block < 4; ++block) {
            Buffer<float>(audio, 0).ramp().mul(3.f).add(-1.5f);
            Buffer<float>(audio, 1).sin(0.017f, 0.13f * block).mul(0.7f);
            effect.updateSmoothedParameters(blockSize);
            effect.process(audio);
            requireSamples(Buffer<float>(audio, 0), blocks.getArray()->getReference(2 * block));
            requireSamples(Buffer<float>(audio, 1), blocks.getArray()->getReference(2 * block + 1));
        }
        ScopedAlloc<float> graphic(blockSize);
        graphic.ramp().add(-0.5f);
        effect.processVertexBuffer(graphic);
        requireSamples(graphic, PresetJson::property(phase, "graphic"));
    }

    class BlockedSnapshot : public WaveshaperState::Snapshot {
    public:
        explicit BlockedSnapshot(const Snapshot& snapshot) : Snapshot(snapshot) {
        }

        double parameterValue(int index) const override {
            if (index == Waveshaper::Postamp) {
                entered.signal();
                release.wait();
            }
            return Snapshot::parameterValue(index);
        }

        mutable juce::WaitableEvent entered;
        mutable juce::WaitableEvent release;
    };
}

TEST_CASE("Headless Waveshaper preserves original enable targets smoothing and oversampling",
          "[cycle][waveshaper-runtime][headless][parity][commands]") {
    const var proof = oracle();
    HeadlessWaveshaper fixture;
    auto& effect = fixture.effect;
    requirePhase(effect, proof, "constructor/empty-disabled");
    REQUIRE(effect.setEnabled(true));
    requirePhase(effect, proof, "constructor/empty-programmatic-enable");
    effect.updateDspSync();
    requirePhase(effect, proof, "constructor/empty-enabled-rasterization");
    REQUIRE(effect.setEnabled(false));
    fixture.useDefaultInputMesh();
    requirePhase(effect, proof, "defaults/mesh-disabled");
    REQUIRE(effect.parameters().readJSON(effect.parameters().writeJSON()));
    REQUIRE(effect.setEnabled(true, true));
    requirePhase(effect, proof, "defaults/applied-and-button-enabled");
    for (double value : { 0.35, 0.7 }) {
        effect.paramChanged(Waveshaper::Preamp, value, true);
        effect.paramChanged(Waveshaper::Postamp, 1.0 - value, true);
        requirePhase(effect, proof, "commands/target-" + String(value, 2), false);
        requirePhase(effect, proof, "commands/settled-" + String(value, 2));
    }
    const int factors[] { 1, 1, 2, 4, 8 };
    for (int id : { 2, 3, 4, 1 }) {
        effect.setPendingOversampleFactor(factors[id]);
        requirePhase(effect, proof, "commands/oversample-id-" + String(id));
    }
    REQUIRE(effect.setEnabled(false, true));
    requirePhase(effect, proof, "commands/disabled-retains-table");
}

TEST_CASE("Headless Waveshaper owns prepared render products across preview empty and missing meshes",
          "[cycle][waveshaper-runtime][headless][parity][resources]") {
    const var proof = oracle();
    HeadlessWaveshaper fixture;
    fixture.useDefaultInputMesh();
    auto& effect = fixture.effect;
    OwnedMesh preview;
    OwnedMesh empty;
    preview.deepCopy(&fixture.mesh);
    preview.getVerts()[1]->values[Vertex::Amp] = 0.7f;
    preview.getVerts()[2]->values[Vertex::Curve] = 0.4f;
    REQUIRE(effect.setEnabled(true, true));
    requirePhase(effect, proof, "selection/original");
    const auto retained = effect.renderProduct();
    const float original = retained.waveY()[0];
    effect.effectiveMeshChanged(LayerGroups::GroupWaveshaper, &preview);
    requirePhase(effect, proof, "selection/preview");
    REQUIRE(retained.waveY()[0] == original);
    effect.effectiveMeshChanged(LayerGroups::GroupWaveshaper, &fixture.mesh);
    requirePhase(effect, proof, "selection/preview-cancel");
    for (float value : { 0.f, 0.37f, 1.f }) {
        // The original Phase/Amp FX point-list render does not consume morph coordinates.
        effect.updateDspSync();
        requirePhase(effect, proof, "morph/" + String(value, 2));
    }
    effect.setMeshAndUpdate(&empty);
    requirePhase(effect, proof, "empty/set-mesh-clears");
    effect.updateDspSync();
    requirePhase(effect, proof, "empty/update-rasterizes-unsampleable");
    effect.setMeshAndUpdate(nullptr);
    requirePhase(effect, proof, "missing/set-null-clears");
    effect.updateDspSync();
    requirePhase(effect, proof, "missing/update-rasterizes-unsampleable");
    effect.setMeshAndUpdate(&fixture.mesh);
    // addLayer emits the current effective mesh before selecting the new layer.
    effect.effectiveMeshChanged(LayerGroups::GroupWaveshaper, &fixture.mesh);
    effect.effectiveMeshChanged(LayerGroups::GroupWaveshaper, &empty);
    requirePhase(effect, proof, "selection/empty-second-layer");
    effect.effectiveMeshChanged(LayerGroups::GroupWaveshaper, &fixture.mesh);
    requirePhase(effect, proof, "selection/restore-first-layer");
    effect.setMeshAndUpdate(nullptr);
    REQUIRE(retained.waveY()[0] == original);
}

TEST_CASE("Headless Waveshaper preserves partial JSON and ordered duplicate XML state",
          "[cycle][waveshaper-runtime][headless][parity][codec]") {
    const var proof = oracle();
    HeadlessWaveshaper fixture;
    fixture.useDefaultInputMesh();
    auto& effect = fixture.effect;
    auto& state = effect.parameters();
    REQUIRE_FALSE(state.readJSON(var()));
    requirePhase(effect, proof, "restore/invalid-json-retains-state");
    const struct Restore {
        const char* name;
        const char* json;
        bool accepted;
    } restores[] {
        { "full", R"({"enabled":true,"oversampleFactor":4,"knobs":[0.6,0.4]})", true },
        { "missing-knobs", R"({"enabled":false,"oversampleFactor":2})", false },
        { "missing-flags", R"({"knobs":[0.2]})", true },
        { "empty-object", R"({})", false },
        { "empty-knobs", R"({"enabled":true,"knobs":[]})", true },
        { "extra-knobs", R"({"enabled":true,"knobs":[0.75,0.3,0.9]})", true }
    };
    for (const auto& restore : restores) {
        REQUIRE(state.readJSON(juce::JSON::parse(restore.json)) == restore.accepted);
        requirePhase(effect, proof, "restore/json-" + String(restore.name));
    }
    juce::XmlElement missing("Effects");
    REQUIRE_FALSE(state.readXML(&missing));
    requirePhase(effect, proof, "restore/xml-missing-effect");
    juce::XmlElement sparse("Effects");
    auto* xml = sparse.createNewChildElement("WaveshaperUI");
    xml->setAttribute("enabled", true);
    xml->setAttribute("oversampleFactor", 8);
    auto* knobs = xml->createNewChildElement("Knobs");
    for (double value : { 0.8, 0.25 }) {
        auto* knob = knobs->createNewChildElement("Knob");
        knob->setAttribute("number", Waveshaper::Postamp);
        knob->setAttribute("value", value);
    }
    knobs->createNewChildElement("Knob")->setAttribute("number", Waveshaper::Preamp);
    REQUIRE(state.readXML(&sparse));
    requirePhase(effect, proof, "restore/xml-sparse-duplicates-default-value");
    xml->deleteAllChildElements();
    REQUIRE(state.readXML(&sparse));
    requirePhase(effect, proof, "restore/xml-missing-knobs");
}

TEST_CASE("Headless Waveshaper prepares real shipped preset meshes and persisted controls",
          "[cycle][waveshaper-runtime][headless][parity][presets]") {
    const var proof = oracle();
    for (const char* name : { "FuzzBass.cyc", "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
        HeadlessWaveshaper fixture;
        const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(file.existsAsFile());
        const var root = PresetFileReader::read(file.getFullPathName(), 0xc0dedbad);
        const var preset = PresetJson::property(root, "preset");
        const var groups = PresetJson::property(PresetJson::property(preset, "meshLibrary"), "groups");
        REQUIRE(groups.getArray() != nullptr);
        const var group = groups.getArray()->getReference(LayerGroups::GroupWaveshaper);
        const var layers = PresetJson::property(group, "layers");
        REQUIRE(layers.getArray() != nullptr);
        const int current = PresetJson::intProperty(group, "current", 0);
        const var layer = layers.getArray()->getReference(current);
        REQUIRE(fixture.mesh.readJSON(PresetJson::property(layer, "mesh")));
        fixture.effect.setMeshAndUpdate(&fixture.mesh);
        const var effects = PresetJson::property(preset, "effects");
        REQUIRE(fixture.effect.parameters().readJSON(PresetJson::property(effects, "Waveshaper")));
        requirePhase(fixture.effect, proof, String(name) + "/loaded");
    }
}

TEST_CASE("Headless engine composition prepares effective Waveshaper meshes with a stable real guide owner",
          "[cycle][waveshaper-runtime][headless][resources][guides][lifetime]") {
    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    HeadlessWaveshaper input;
    input.useDefaultInputMesh();
    SingletonRepo repo;
    AppConstants constants(&repo);
    EditWatcher watcher(&repo);
    MeshLibrary library(&repo);
    Document document(&repo);
    repo.addExternal(&constants);
    repo.addExternal(&watcher);
    repo.addExternal(&library);
    repo.addExternal(&document);
    constants.setConstant(Constants::MaxBufferSize, 8192);
    constants.setConstant(Constants::MaxCyclePeriod, 4096);
    constants.setConstant(Constants::WaveshaperPadding, 0.125);
    for (int group = 0; group <= LayerGroups::GroupWaveshaper; ++group) {
        library.addGroup(MeshLibrary::TypeMesh);
    }
    library.addLayer(LayerGroups::GroupWaveshaper);
    library.addLayer(LayerGroups::GroupGuideCurve);
    auto* mesh = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
    mesh->deepCopy(&input.mesh);
    GuideCurveMesh::initialiseIfNeeded(library.getCurrentMesh(LayerGroups::GroupGuideCurve));
    GuideCurveRuntime guides(&repo);
    repo.setGuideCurveProvider(&guides);
    guides.prepareAllTables();
    const auto preparations = guides.preparationCount();
    const auto* table = guides.getTable(0).get();
    const auto decodes = Mesh::getJsonReadCount();
    Rasterization::SnapshotView retained;
    {
        Waveshaper effect(&repo);
        effect.init();
        effect.setEnabled(true);
        REQUIRE(effect.renderProduct().isSampleable());
        float original = 0.75f;
        effect.linInterpTable(original);
        library.addLayer(LayerGroups::GroupWaveshaper);
        auto* second = library.getMesh(LayerGroups::GroupWaveshaper, 1);
        second->deepCopy(mesh);
        second->getVerts()[1]->values[Vertex::Amp] = 0.7f;
        library.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
        float selected = 0.75f;
        effect.linInterpTable(selected);
        REQUIRE(selected != original);
        library.beginPreviewMesh(LayerGroups::GroupWaveshaper, mesh);
        float preview = 0.75f;
        effect.linInterpTable(preview);
        REQUIRE(preview == original);
        library.endPreviewMesh(LayerGroups::GroupWaveshaper);
        retained = effect.renderProduct();
        float restored = 0.75f;
        effect.linInterpTable(restored);
        REQUIRE(restored == selected);
        juce::AudioSampleBuffer audio(2, blockSize);
        Buffer<float>(audio, 0).ramp().add(-0.5f);
        Buffer<float>(audio, 1).ramp().add(-0.5f);
        effect.process(audio);
        REQUIRE(Buffer<float>(audio, 0).normL2() > 0.f);
    }
    REQUIRE(retained.isSampleable());
    REQUIRE(retained.waveY().size() > 0);
    REQUIRE(repo.getGuideCurveProviderPtr() == &guides);
    REQUIRE(guides.preparationCount() == preparations);
    REQUIRE(guides.getTable(0).get() == table);
    REQUIRE(Mesh::getJsonReadCount() == decodes);
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messageManager);
    repo.setGuideCurveProvider(nullptr);
}

TEST_CASE("Waveshaper commands stay authoritative before display and reject nonfinite targets",
          "[cycle][waveshaper-runtime][headless][commands]") {
    HeadlessWaveshaper fixture;
    fixture.useDefaultInputMesh();
    auto& effect = fixture.effect;
    auto& state = effect.parameters();
    effect.setEnabled(true);
    effect.paramChanged(Waveshaper::Preamp, 0.3, true);
    effect.paramChanged(Waveshaper::Postamp, 0.4, true);
    effect.updateParametersToTarget();
    juce::AudioSampleBuffer first(2, blockSize);
    Buffer<float>(first, 0).ramp().add(-0.5f);
    Buffer<float>(first, 1).ramp().add(-0.5f);
    effect.process(first);
    effect.paramChanged(Waveshaper::Preamp, 0.7, true);
    effect.paramChanged(Waveshaper::Postamp, 0.6, true);
    const auto saved = state.snapshot();
    REQUIRE(saved.parameterValue(Waveshaper::Preamp) == 0.7);
    REQUIRE(saved.parameterValue(Waveshaper::Postamp) == 0.6);
    effect.updateParametersToTarget();
    juce::AudioSampleBuffer second(2, blockSize);
    Buffer<float>(second, 0).ramp().add(-0.5f);
    Buffer<float>(second, 1).ramp().add(-0.5f);
    effect.process(second);
    Buffer<float>(second, 0).sub(Buffer<float>(first, 0));
    REQUIRE(Buffer<float>(second, 0).normL2() > 0.f);
    const auto revision = state.revision();
    REQUIRE_FALSE(effect.paramChanged(Waveshaper::Preamp, std::numeric_limits<double>::infinity(), true));
    REQUIRE_FALSE(effect.paramChanged(Waveshaper::Postamp, std::numeric_limits<double>::quiet_NaN(), true));
    REQUIRE(state.revision() == revision);
    REQUIRE(state.parameterValue(Waveshaper::Preamp) == 0.7);
    REQUIRE(state.parameterValue(Waveshaper::Postamp) == 0.6);
    effect.paramChanged(Waveshaper::Preamp, 1.1, true);
    REQUIRE(state.commandValue(Waveshaper::Preamp) == 1.1);
    REQUIRE(state.parameterValue(Waveshaper::Preamp) == 1.0);
}

TEST_CASE("Waveshaper serializer encodes detached fixed values without holding the command gate",
          "[cycle][waveshaper-runtime][headless][concurrency][codec]") {
    bool xml = false;
    SECTION("JSON") {
    }
    SECTION("XML") {
        xml = true;
    }
    HeadlessWaveshaper fixture;
    auto& state = fixture.effect.parameters();
    state.setParameter(Waveshaper::Preamp, 0.2);
    state.setParameter(Waveshaper::Postamp, 0.8);
    const auto beforeJSON = state.writeJSON();
    juce::XmlElement beforeXML("Effects");
    state.writeXML(&beforeXML);
    BlockedSnapshot snapshot(state.snapshot());
    var savedJSON;
    juce::XmlElement savedXML("Effects");
    std::thread serializer([&] {
        if (xml) {
            snapshot.writeXML(&savedXML);
        } else {
            savedJSON = snapshot.writeJSON();
        }
    });
    const bool entered = snapshot.entered.wait(2000);
    juce::WaitableEvent completed;
    std::thread commands([&] {
        state.setParameter(Waveshaper::Preamp, 0.75);
        state.setParameter(Waveshaper::Postamp, 0.25);
        state.setEnabled(true);
        completed.signal();
    });
    const bool progressed = completed.wait(2000);
    snapshot.release.signal();
    commands.join();
    serializer.join();
    REQUIRE(entered);
    REQUIRE(progressed);
    REQUIRE(state.parameterValue(Waveshaper::Preamp) == 0.75);
    REQUIRE(state.parameterValue(Waveshaper::Postamp) == 0.25);
    if (xml) {
        REQUIRE(savedXML.toString() == beforeXML.toString());
    } else {
        REQUIRE(juce::JSON::toString(savedJSON) == juce::JSON::toString(beforeJSON));
    }
}

TEST_CASE("Fixed Waveshaper snapshots complete during sustained command publication",
          "[cycle][waveshaper-runtime][headless][concurrency][capture]") {
    HeadlessWaveshaper fixture;
    auto& state = fixture.effect.parameters();
    std::atomic<bool> stop { false };
    std::atomic<int> commands {};
    juce::WaitableEvent started;
    std::thread writer([&] {
        while (!stop.load()) {
            state.setParameter(Waveshaper::Preamp, 0.25);
            state.setParameter(Waveshaper::Postamp, 0.75);
            state.setParameter(Waveshaper::Preamp, 0.75);
            state.setParameter(Waveshaper::Postamp, 0.25);
            ++commands;
            started.signal();
        }
    });
    const bool running = started.wait(2000);
    std::uint64_t revision {};
    bool consistent = true;
    for (int index = 0; index < 1000; ++index) {
        const auto snapshot = state.snapshot();
        consistent &= snapshot.revision >= revision;
        consistent &= snapshot.parameterValue(0) >= 0.0 && snapshot.parameterValue(0) <= 1.0;
        consistent &= snapshot.parameterValue(1) >= 0.0 && snapshot.parameterValue(1) <= 1.0;
        revision = snapshot.revision;
        std::this_thread::yield();
    }
    stop.store(true);
    writer.join();
    REQUIRE(running);
    REQUIRE(commands.load() > 0);
    REQUIRE(consistent);
}
