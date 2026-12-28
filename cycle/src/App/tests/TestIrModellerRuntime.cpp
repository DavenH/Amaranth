#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>

#include <App/AppConstants.h>
#include <App/Doc/PresetFileReader.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Curve.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/IrModellerTestSupport.h"
#include "Support/IrImportGraphicReference.h"
#include "../MeshDefaults.h"
#include "../../Util/CycleEnums.h"

namespace {
    using IrModellerTestSupport::floatBytes;
    using IrModellerTestSupport::KnownWaves;
    using juce::String;
    using juce::var;

    using IrModellerTestSupport::HeadlessIrModeller;
    using IrModellerTestSupport::OwnedMesh;

    var oracle() {
        const char* path = std::getenv("AMARANTH_IR_MODELLER_REFERENCE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_IR_MODELLER_REFERENCE to the independent original IR artifact");
        }
        const var proof = juce::JSON::parse(juce::File(String::fromUTF8(path)));
        REQUIRE(proof.getDynamicObject() != nullptr);
        return IrImportGraphicReference::qualifiedProof(proof);
    }

    void requireEqual(const var& actual, const var& expected, const char* field) {
        INFO("IR field=" << field);
        REQUIRE(juce::JSON::toString(actual) == juce::JSON::toString(expected));
    }

    void requireAudio(HeadlessIrModeller& fixture, const var& expected, bool settle) {
        auto& effect = fixture.effect;
        const int length = juce::jmax(effect.getImpulseLength(), effect.getGraphicImpulse().size());
        const int blocks = juce::jmax(8, (length + fixture.blockSize - 1) / fixture.blockSize + 2);
        const var outputs = PresetJson::property(expected, "blocks");
        REQUIRE(outputs.getArray() != nullptr);
        REQUIRE(outputs.getArray()->size() == 2 * blocks);
        REQUIRE(PresetJson::intProperty(expected, "blockSize") == fixture.blockSize);
        if (settle) {
            effect.updateParametersToTarget();
        }
        juce::AudioSampleBuffer audio(2, fixture.blockSize);
        double energy {};
        for (int block = 0; block < blocks; ++block) {
            audio.clear();
            if (block == 0) {
                audio.setSample(0, 0, 1.f);
                audio.setSample(1, 0, 0.5f);
            }
            effect.updateSmoothedParameters(fixture.blockSize);
            effect.process(audio);
            for (int channel = 0; channel < 2; ++channel) {
                Buffer<float> samples(audio, channel);
                const float norm = samples.normL2();
                REQUIRE(std::isfinite(norm));
                energy += norm;
                requireEqual(floatBytes(samples), outputs.getArray()->getReference(2 * block + channel), "audio bytes");
            }
        }
        // The original artifact encodes this derived double at JUCE JSON's default precision.
        // The native Float32 blocks above remain an exact, independent sample oracle.
        requireEqual(var(energy), PresetJson::property(expected, "energy"), "encoded energy summary");
    }

    void requireGraphics(IrModeller& effect, const var& expected) {
        REQUIRE(expected.getArray() != nullptr);
        REQUIRE(expected.getArray()->size() == 2);
        effect.updateGraphicConvState(128, false);
        ScopedAlloc<float> input(128);
        for (int block = 0; block < 2; ++block) {
            input.ramp().add(-0.5f);
            effect.processVertexBuffer(input);
            REQUIRE(std::isfinite(input.normL2()));
            requireEqual(floatBytes(input), expected.getArray()->getReference(block), "graphic bytes");
        }
    }

    void requireRasterizer(IrModeller& effect, const var& expected) {
        const auto snapshot = effect.renderProduct();
        requireEqual(floatBytes(snapshot.waveX()), PresetJson::property(expected, "waveX"), "wave X bytes");
        requireEqual(floatBytes(snapshot.waveY()), PresetJson::property(expected, "waveY"), "wave Y bytes");
        REQUIRE(snapshot.isSampleable() == PresetJson::boolProperty(expected, "sampleable"));
        REQUIRE(snapshot.paddingSize() == PresetJson::intProperty(expected, "padding"));
        juce::Array<var> intercepts;
        for (const auto& intercept : snapshot.intercepts()) {
            intercepts.add(var(juce::Array<var> { double(intercept.x), double(intercept.y), double(intercept.shp) }));
        }
        requireEqual(var(intercepts), PresetJson::property(expected, "intercepts"), "intercepts");
    }

    void requirePhase(HeadlessIrModeller& fixture, const var& proof, const String& name, bool settle = true) {
        INFO("headless IR phase=" << name.toStdString());
        const var phase = PresetJson::property(proof, name);
        REQUIRE(phase.getDynamicObject() != nullptr);
        auto& effect = fixture.effect;
        requireEqual(effect.parameters().writeJSON(), PresetJson::property(phase, "state"), "state");
        juce::XmlElement xml("Effects");
        effect.parameters().writeXML(&xml);
        REQUIRE(xml.toString() == PresetJson::stringProperty(phase, "xml"));
        requireEqual(ConvTest::state(effect), PresetJson::property(phase, "beforeAudio"), "beforeAudio");
        requireAudio(fixture, PresetJson::property(phase, "audio"), settle);
        requireEqual(ConvTest::state(effect), PresetJson::property(phase, "afterAudio"), "afterAudio");
        requireEqual(effect.parameters().writeJSON(), PresetJson::property(phase, "stateAfterAudio"), "stateAfterAudio");
        if (effect.willBeEnabled()) {
            requireGraphics(effect, PresetJson::property(phase, "graphicOutput"));
        }
        requireEqual(ConvTest::state(effect), PresetJson::property(phase, "afterGraphics"), "afterGraphics");
        requireRasterizer(effect, PresetJson::property(phase, "rasterizer"));
        auto* mesh = fixture.library.getEffectiveMesh(LayerGroups::GroupIrModeller);
        requireEqual(mesh != nullptr ? mesh->writeJSON() : var(), PresetJson::property(phase, "mesh"), "mesh");
    }

    var waveState(const juce::File& file, bool loaded) {
        auto result = PresetJson::object();
        result->setProperty("enabled", true);
        result->setProperty("waveLoaded", loaded);
        result->setProperty("wavePath", file.getFullPathName());
        result->setProperty("knobs", var(juce::Array<var> { 0.3, 0.6, 0.2 }));
        return PresetJson::toVar(result);
    }
}

TEST_CASE("Every frozen IR energy summary round-trips from its exact native sample bytes",
          "[cycle][ir-modeller-runtime][headless][parity][summary-encoding]") {
    const var proof = oracle();
    const auto& phases = proof.getDynamicObject()->getProperties();
    auto audit = PresetJson::object();
    auto summaries = PresetJson::object();
    int summaryCount {};
    int blockCount {};
    int roundedCount {};
    for (int index = 0; index < phases.size(); ++index) {
        const auto audio = PresetJson::property(phases.getValueAt(index), "audio");
        const auto* blocks = PresetJson::getArray(PresetJson::property(audio, "blocks"));
        if (blocks == nullptr) {
            continue;
        }
        INFO("frozen IR summary=" << phases.getName(index).toString().toStdString());
        juce::AudioSampleBuffer capturedAudio(2, PresetJson::intProperty(audio, "blockSize"));
        double energy {};
        int channel {};
        for (const auto& block : *blocks) {
            const int count = PresetJson::intProperty(block, "samples");
            juce::MemoryBlock bytes;
            REQUIRE(bytes.fromBase64Encoding(PresetJson::stringProperty(block, "nativeFloat32")));
            REQUIRE(bytes.getSize() == static_cast<size_t>(count) * sizeof(float));
            // Repeat the original IPP reduction in its AudioBuffer storage/alignment.
            Buffer<float> samples(capturedAudio, channel);
            REQUIRE(samples.size() == count);
            Buffer<float>(static_cast<float*>(bytes.getData()), count).copyTo(samples);
            const float norm = samples.normL2();
            energy += norm;
            channel = 1 - channel;
            ++blockCount;
        }
        const double saved = PresetJson::doubleProperty(audio, "energy");
        const auto encoded = juce::JSON::toString(var(energy));
        const auto roundTripped = juce::JSON::parse("{\"energy\":" + encoded + "}");
        REQUIRE(PresetJson::doubleProperty(roundTripped, "energy") == saved);
        const bool rounded = energy != saved;
        roundedCount += rounded ? 1 : 0;
        ++summaryCount;
        auto summary = PresetJson::object();
        summary->setProperty("nativeEnergy17Digits", juce::String::formatted("%.17g", energy));
        summary->setProperty("savedEnergy17Digits", juce::String::formatted("%.17g", saved));
        summary->setProperty("encodedEnergy", encoded);
        summary->setProperty("roundTripLoss", rounded);
        summaries->setProperty(phases.getName(index), PresetJson::toVar(summary));
    }
    REQUIRE(summaryCount == 62);
    REQUIRE(roundedCount > 0);
    audit->setProperty("summaries", summaryCount);
    audit->setProperty("nativeAudioBlocks", blockCount);
    audit->setProperty("roundTripLosses", roundedCount);
    audit->setProperty("phases", PresetJson::toVar(summaries));
    if (const char* path = std::getenv("AMARANTH_IR_MODELLER_SUMMARY_AUDIT")) {
        REQUIRE(juce::File(String::fromUTF8(path)).replaceWithText(juce::JSON::toString(PresetJson::toVar(audit))));
    }
}

TEST_CASE("Headless IR preserves constructor versus applied defaults and real two-target audio sequences",
          "[cycle][ir-modeller-runtime][headless][parity][commands]") {
    const var proof = oracle();
    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    HeadlessIrModeller fixture;
    auto& effect = fixture.effect;
    requirePhase(fixture, proof, "constructor/cold");
    effect.setEnabled(true);
    requirePhase(fixture, proof, "constructor/enabled-without-applied-length");
    effect.setEnabled(false);
    requirePhase(fixture, proof, "constructor/programmatic-disable");
    fixture.applyDefaultMesh();
    requirePhase(fixture, proof, "defaults/mesh-before-controls");
    fixture.applyDisplayedDefaults();
    requirePhase(fixture, proof, "defaults/displayed-controls-applied");
    effect.setEnabled(true, true);
    requirePhase(fixture, proof, "enable/button");
    for (int index = 0; index < 2; ++index) {
        effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(index == 0 ? 512 : 2048));
        effect.setParameter(IrModeller::Postamp, index == 0 ? 0.35 : 0.65);
        effect.setParameter(IrModeller::Highpass, index == 0 ? 0.2 : 0.6);
        requirePhase(fixture, proof, "commands/inline-target-" + String(index + 1), false);
    }
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(1024));
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(4096));
    requirePhase(fixture, proof, "commands/two-length-targets-before-audio");
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(1024));
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(4096));
    requirePhase(fixture, proof, "commands/return-to-applied-length-before-audio");
    effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(8192));
    requirePhase(fixture, proof, "commands/length-8192");
    fixture.blockSize = 64;
    effect.bufferSizeChanged(fixture.blockSize);
    effect.samplerateChanged(48000);
    requirePhase(fixture, proof, "host/block-64-rate-48000");
    fixture.blockSize = 256;
    effect.bufferSizeChanged(fixture.blockSize);
    effect.samplerateChanged(44100);
    requirePhase(fixture, proof, "host/block-256-rate-44100");
    effect.setEnabled(false, true);
    requirePhase(fixture, proof, "enable/disabled-retains-resources");
    effect.setEnabled(true, true);
    requirePhase(fixture, proof, "enable/reenabled");
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messageManager);
}

TEST_CASE("Headless IR retains original preview empty missing and singleton resource semantics",
          "[cycle][ir-modeller-runtime][headless][parity][resources]") {
    const var proof = oracle();
    OwnedMesh preview;
    OwnedMesh singleton;
    singleton.addVertex(new Vertex(0.5f, 0.5f));
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    auto& library = fixture.library;
    auto& effect = fixture.effect;
    auto* original = library.getCurrentMesh(LayerGroups::GroupIrModeller);
    preview.deepCopy(original);
    preview.getVerts()[4]->values[Vertex::Amp] = 0.7f;
    effect.setEnabled(true);
    requirePhase(fixture, proof, "selection/original");
    library.beginPreviewMesh(LayerGroups::GroupIrModeller, &preview);
    requirePhase(fixture, proof, "selection/preview");
    library.endPreviewMesh(LayerGroups::GroupIrModeller);
    requirePhase(fixture, proof, "selection/preview-cancel");
    library.addLayer(LayerGroups::GroupIrModeller);
    library.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
    requirePhase(fixture, proof, "selection/empty-layer");
    library.setCurrentIndex(LayerGroups::GroupIrModeller, 0);
    requirePhase(fixture, proof, "selection/restored-layer");
    library.setCurrentMesh(LayerGroups::GroupIrModeller, nullptr);
    requirePhase(fixture, proof, "selection/missing-current-mesh");
    effect.updateDspSync();
    requirePhase(fixture, proof, "selection/missing-current-mesh-sync");
    library.setCurrentMesh(LayerGroups::GroupIrModeller, original);
    requirePhase(fixture, proof, "selection/restored-after-missing");
    effect.setMeshAndUpdate(&singleton);
    requirePhase(fixture, proof, "selection/singleton-provider");
    effect.setMeshAndUpdate(original);
    requirePhase(fixture, proof, "selection/restored-after-singleton");
}

TEST_CASE("Headless IR codec preserves reset order sparse arrays duplicates and missing sections",
          "[cycle][ir-modeller-runtime][headless][parity][codec]") {
    const var proof = oracle();
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    auto& effect = fixture.effect;
    auto& state = effect.parameters();
    effect.setParameter(IrModeller::Highpass, 0.4);
    effect.setParameter(IrModeller::Postamp, 0.6);
    const auto before = state.writeJSON();
    REQUIRE_FALSE(state.readJSON(var()));
    requireEqual(state.writeJSON(), before, "invalid object retains state");
    requirePhase(fixture, proof, "codec/invalid-json-retains-state");
    const struct Restore {
        const char* name;
        const char* json;
    } restores[] {
        { "full", R"({"enabled":true,"waveLoaded":false,"wavePath":"ignored.wav","knobs":[0.45,0.7,0.3]})" },
        { "missing-knobs", R"({"enabled":false})" },
        { "empty-object", R"({})" },
        { "partial-knobs", R"({"enabled":true,"knobs":[0.3]})" },
        { "empty-knobs", R"({"enabled":true,"knobs":[]})" },
        { "object-knobs", R"({"knobs":[{}, {"value":0.4}, {"value":0.2}, 0.9]})" }
    };
    for (const auto& restore : restores) {
        REQUIRE(state.readJSON(juce::JSON::parse(restore.json)));
        requirePhase(fixture, proof, "codec/json-" + String(restore.name));
    }
    juce::XmlElement missing("Effects");
    REQUIRE(state.readXML(&missing));
    requirePhase(fixture, proof, "codec/xml-missing-effect-retains-state");
    juce::XmlElement sparse("Effects");
    auto* xml = sparse.createNewChildElement("IrModellerUI");
    xml->setAttribute("enabled", true);
    auto* knobs = xml->createNewChildElement("Knobs");
    for (double value : { 0.25, 0.75 }) {
        auto* knob = knobs->createNewChildElement("Knob");
        knob->setAttribute("number", IrModeller::Postamp);
        knob->setAttribute("value", value);
    }
    auto* length = knobs->createNewChildElement("Knob");
    length->setAttribute("number", IrModeller::Length);
    length->setAttribute("value", IrModeller::calcKnobValue(1024));
    knobs->createNewChildElement("Knob")->setAttribute("number", IrModeller::Highpass);
    knobs->createNewChildElement("Knob")->setAttribute("number", 99);
    REQUIRE(state.readXML(&sparse));
    requirePhase(fixture, proof, "codec/xml-ordered-duplicates-and-fallback");
    xml->deleteAllChildElements();
    REQUIRE(state.readXML(&sparse));
    requirePhase(fixture, proof, "codec/xml-missing-knobs");
}

TEST_CASE("Headless IR decoder import unload and codec restore preserve actual original sample bytes",
          "[cycle][ir-modeller-runtime][headless][parity][wave]") {
    const var proof = oracle();
    KnownWaves files;
    for (const auto& file : { files.mono, files.stereo }) {
        juce::MemoryBlock data;
        REQUIRE(file.loadFileAsData(data));
        const auto input = PresetJson::property(proof, "input/" + file.getFileName());
        REQUIRE(data.toBase64Encoding() == PresetJson::stringProperty(input, "wavBytes"));
    }
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    auto& effect = fixture.effect;
    auto& state = effect.parameters();
    effect.setEnabled(true);
    requirePhase(fixture, proof, "wave/mesh-source");
    REQUIRE(effect.loadWaveFile(files.mono.getFullPathName()) == 0);
    requirePhase(fixture, proof, "wave/mono-import-before-explicit-refresh");
    effect.updateDspSync();
    requirePhase(fixture, proof, "wave/mono-refreshed");
    REQUIRE(effect.loadWaveFile(files.stereo.getFullPathName()) == 0);
    requirePhase(fixture, proof, "wave/stereo-import-before-explicit-refresh");
    effect.updateDspSync();
    requirePhase(fixture, proof, "wave/stereo-refreshed");
    for (double value : { 0.2, 0.7 }) {
        effect.setParameter(IrModeller::Highpass, value);
        effect.setParameter(IrModeller::Postamp, 1.0 - value);
        requirePhase(fixture, proof, "wave/target-" + String(value, 1), false);
    }
    effect.setEnabled(false);
    requirePhase(fixture, proof, "wave/disabled-retains-decoded-wave");
    effect.setEnabled(true);
    REQUIRE(effect.loadWaveSource(files.missing.getFullPathName()) == -3);
    requirePhase(fixture, proof, "wave/missing-file-retains-decoded-wave");
    REQUIRE(effect.loadWaveSource(files.invalid.getFullPathName()) == -1);
    requirePhase(fixture, proof, "wave/invalid-file-retains-decoded-wave");
    REQUIRE(state.readJSON(waveState(files.missing, true)));
    requirePhase(fixture, proof, "wave/json-missing-file-after-existing-wave");
    REQUIRE(state.readJSON(waveState(files.mono, false)));
    requirePhase(fixture, proof, "wave/json-false-loaded-flag-after-existing-wave");
    effect.setPendingAction(IrModeller::unloadWav);
    requirePhase(fixture, proof, "wave/unload-button-before-audio");
    requirePhase(fixture, proof, "wave/unloaded-mesh-source");
    REQUIRE(state.readJSON(waveState(files.stereo, true)));
    requirePhase(fixture, proof, "wave/json-load-keeps-persisted-path-distinct");
    effect.updateDspSync();
    requirePhase(fixture, proof, "wave/json-load-refreshed");
}

TEST_CASE("Headless IR XML wave restore keeps missing and false-loaded semantics",
          "[cycle][ir-modeller-runtime][headless][parity][wave][codec]") {
    const var proof = oracle();
    KnownWaves files;
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    juce::XmlElement registry("Effects");
    auto* xml = registry.createNewChildElement("IrModellerUI");
    xml->setAttribute("enabled", true);
    xml->setAttribute("waveLoaded", true);
    xml->setAttribute("wavePath", files.mono.getFullPathName());
    REQUIRE(fixture.effect.parameters().readXML(&registry));
    requirePhase(fixture, proof, "wave/xml-load-without-knobs");
    xml->setAttribute("wavePath", files.missing.getFullPathName());
    REQUIRE(fixture.effect.parameters().readXML(&registry));
    requirePhase(fixture, proof, "wave/xml-missing-file-retains-wave");
    xml->setAttribute("waveLoaded", false);
    REQUIRE(fixture.effect.parameters().readXML(&registry));
    requirePhase(fixture, proof, "wave/xml-false-loaded-flag-retains-wave");
}

TEST_CASE("Headless IR prepares shipped preset resources through original codecs and post-load commands",
          "[cycle][ir-modeller-runtime][headless][parity][presets]") {
    const var proof = oracle();
    for (const char* name : { "FuzzBass.cyc", "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
        HeadlessIrModeller fixture;
        const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        const var root = PresetFileReader::read(file.getFullPathName(), 0xc0dedbad);
        const var preset = PresetJson::property(root, "preset");
        REQUIRE(fixture.library.readJSON(PresetJson::property(preset, "meshLibrary")));
        REQUIRE(fixture.effect.parameters().readJSON(
                PresetJson::property(PresetJson::property(preset, "effects"), "ImpulseModeller")));
        requirePhase(fixture, proof, String(name) + "/document-loaded");
        for (auto& layer : fixture.library.getLayerGroup(LayerGroups::GroupIrModeller).layers) {
            MeshDefaults::migrateLegacyPaddingIfNeeded(&fixture.repo, LayerGroups::GroupIrModeller, layer.mesh);
        }
        auto* mesh = fixture.library.getCurrentMesh(LayerGroups::GroupIrModeller);
        if (mesh != nullptr) {
            fixture.effect.setMeshAndUpdate(mesh);
        }
        fixture.effect.updateDspSync();
        requirePhase(fixture, proof, String(name) + "/file-manager-post-load");
    }
}
