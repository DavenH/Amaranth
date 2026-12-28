#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <JuceHeader.h>

#include "Support/CycleTestHarness.h"
#include "../../UI/Panels/ModMatrixPanel.h"
#include "../../Audio/ModulationService.h"
#include "../../Util/CycleEnums.h"

using Catch::Approx;
using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;
using Matrix = ModMatrixPanel;
using namespace juce;

namespace {
    void requireMatrixSchema(const var& state) {
        REQUIRE(state.getDynamicObject() != nullptr);
        REQUIRE(state.getDynamicObject()->getProperties().size() == 4);
        for (const char* key : { "inputs", "outputs", "mappings", "utilities" }) {
            REQUIRE(PresetJson::property(state, key).isArray());
        }
        for (const char* key : { "inputs", "outputs" }) {
            for (const auto& id : *PresetJson::property(state, key).getArray()) {
                REQUIRE(id.isInt());
            }
        }
        for (const auto& mapping : *PresetJson::property(state, "mappings").getArray()) {
            REQUIRE(mapping.getDynamicObject() != nullptr);
            REQUIRE(mapping.getDynamicObject()->getProperties().size() == 3);
            for (const char* key : { "in", "out", "dim" }) {
                REQUIRE(PresetJson::property(mapping, key).isInt());
            }
        }
        REQUIRE(PresetJson::property(state, "utilities").getArray()->size() == 20);
    }

    void capture(PresetJson::Object& steps, const String& name, const var& state) {
        INFO("modulation step=" << name.toStdString());
        requireMatrixSchema(state);
        REQUIRE_FALSE(steps->hasProperty(name));
        steps->setProperty(name, state);
    }

    void requireSameWiring(const var& actual, const var& expected) {
        for (const char* key : { "inputs", "outputs", "mappings" }) {
            INFO("ordered matrix field=" << key);
            REQUIRE(JSON::toString(PresetJson::property(actual, key))
                    == JSON::toString(PresetJson::property(expected, key)));
        }
    }

    void requireAssignment(Matrix& panel, int output, int dimension, int input) {
        int count = 0;
        for (const auto& mapping : panel.getMappings()) {
            if (mapping.out == output && mapping.dim == dimension) {
                REQUIRE(mapping.in == input);
                ++count;
            }
        }
        REQUIRE(count == 1);
    }

    void setUtilities(Matrix& panel, double first, double last) {
        // Synchronous publication deliberately excludes the deferred-display characterization.
        panel.getParamGroup().setKnobValue(0, first, false);
        panel.getParamGroup().setKnobValue(19, last, false);
        REQUIRE(panel.getUtilityValue(0) == Approx(first));
        REQUIRE(panel.getUtilityValue(19) == Approx(last));
        const var utilities = PresetJson::property(panel.writeJSON(), "utilities");
        REQUIRE(double(utilities.getArray()->getReference(0)) == Approx(first));
        REQUIRE(double(utilities.getArray()->getReference(19)) == Approx(last));
    }

    void captureXmlRoundtrip(Matrix& panel, PresetJson::Object& steps, const String& prefix) {
        setUtilities(panel, 0.25, 0.75);
        const var before = panel.writeJSON();
        capture(steps, prefix + "/xml-source", before);
        XmlElement xml("Preset");
        panel.writeXML(&xml);
        const auto* matrix = xml.getChildByName("ModMatrix");
        REQUIRE(matrix != nullptr);
        REQUIRE(matrix->getNumChildElements() == 3);
        for (const char* tag : { "Inputs", "Outputs", "Mappings" }) {
            REQUIRE(matrix->getChildByName(tag) != nullptr);
        }
        steps->setProperty(prefix + "/xml-written", xml.toString());
        panel.initializeDefaults();
        REQUIRE(panel.readXML(&xml));
        const var after = panel.writeJSON();
        REQUIRE(JSON::toString(after) == JSON::toString(before));
        capture(steps, prefix + "/xml-read", after);
    }

    void capturePreset(PresetJson::Object& steps, const String& name) {
        CycleTestHarness harness;
        auto& repo = harness.getRepo();
        auto& panel = repo.get<Matrix>("ModMatrixPanel");
        const File file(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(file.existsAsFile());
        const var decoded = Document::readPresetJSON(file.getFullPathName(), 0xc0dedbad);
        REQUIRE(PresetJson::stringProperty(decoded, "format") == "amaranth-preset");
        REQUIRE(PresetJson::intProperty(decoded, "schemaVersion") == 2);
        const var matrix = PresetJson::property(PresetJson::property(decoded, "preset"), "modMatrix");
        capture(steps, name + "/decoded", matrix);
        ScopedPresetLoadSuppression suppression(repo);
        REQUIRE(repo.get<Document>("Document").open(file.getFullPathName()));
        requireSameWiring(panel.writeJSON(), matrix);
        capture(steps, name + "/applied", panel.writeJSON());
        captureXmlRoundtrip(panel, steps, name);
    }

    void exerciseUtilities(Matrix& panel, PresetJson::Object& steps) {
        panel.initializeDefaults();
        const var defaults = panel.writeJSON();
        for (const auto& output : panel.getOutputs()) {
            requireAssignment(panel, output.id, Matrix::RedDim, Matrix::KeyScale);
            requireAssignment(panel, output.id, Matrix::BlueDim, Matrix::ModWheel);
            if (output.id < Matrix::VolEnvId) {
                requireAssignment(panel, output.id, Matrix::YellowDim, Matrix::VoiceTime);
            }
        }
        capture(steps, "defaults/initial", defaults);
        setUtilities(panel, 0.25, 0.75);
        capture(steps, "utilities/update-one", panel.writeJSON());
        setUtilities(panel, 0.625, 0.125);
        const var updated = panel.writeJSON();
        requireSameWiring(updated, defaults);
        capture(steps, "utilities/update-two", updated);
        panel.initializeDefaults();
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(updated));
        capture(steps, "defaults/preserve-utilities", panel.writeJSON());
        setUtilities(panel, 0.0, 0.0);
        REQUIRE(panel.readJSON(updated));
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(updated));
        capture(steps, "utilities/json-roundtrip", panel.writeJSON());
        var withoutUtilities = panel.writeJSON();
        withoutUtilities.getDynamicObject()->removeProperty("utilities");
        REQUIRE(panel.readJSON(withoutUtilities));
        const var reset = panel.writeJSON();
        for (const auto& value : *PresetJson::property(reset, "utilities").getArray()) {
            REQUIRE(double(value) == 0.0);
        }
        requireSameWiring(reset, updated);
        capture(steps, "utilities/missing-field-reset", reset);
    }

    int headerIndex(const Array<Matrix::HeaderElement>& headers, int id) {
        for (int index = 0; index < headers.size(); ++index) {
            if (headers.getReference(index).id == id) {
                return index;
            }
        }
        FAIL("Expected matrix header " << id);
        return -1;
    }

    void exerciseEdits(Matrix& panel, PresetJson::Object& steps) {
        const int output = Matrix::TimeSurfId;
        panel.setMatrixCell(Matrix::Velocity, output, Matrix::RedDim);
        requireAssignment(panel, output, Matrix::RedDim, Matrix::Velocity);
        REQUIRE(panel.indexOfMapping(Matrix::KeyScale, output) == -1);
        requireAssignment(panel, output, Matrix::BlueDim, Matrix::ModWheel);
        requireAssignment(panel, Matrix::HarmMagId, Matrix::RedDim, Matrix::KeyScale);
        capture(steps, "edits/velocity-displaces-key", panel.writeJSON());
        panel.setMatrixCell(Matrix::ModWheel, output, Matrix::RedDim);
        requireAssignment(panel, output, Matrix::RedDim, Matrix::ModWheel);
        REQUIRE(panel.indexOfMapping(Matrix::Velocity, output) == -1);
        capture(steps, "edits/wheel-displaces-velocity", panel.writeJSON());
        for (int dimension : { Matrix::RedDim, Matrix::BlueDim, Matrix::NullDim }) {
            panel.cycleDimensionMapping(headerIndex(panel.getInputs(), Matrix::Velocity), headerIndex(panel.getOutputs(), output));
            if (dimension == Matrix::NullDim) {
                REQUIRE(panel.indexOfMapping(Matrix::Velocity, output) == -1);
            } else {
                requireAssignment(panel, output, dimension, Matrix::Velocity);
            }
            capture(steps, "edits/cycle-" + String(dimension), panel.writeJSON());
        }
        panel.setMatrixCell(Matrix::Velocity, output, Matrix::NullDim);
        const var beforeLocked = panel.writeJSON();
        panel.cycleDimensionMapping(headerIndex(panel.getInputs(), Matrix::VoiceTime), headerIndex(panel.getOutputs(), output));
        panel.cycleDimensionMapping(headerIndex(panel.getInputs(), Matrix::VoiceTime), headerIndex(panel.getOutputs(), Matrix::VolEnvId));
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(beforeLocked));
        capture(steps, "edits/none-and-locked-cells", panel.writeJSON());
    }

    var withoutOutput(const var& state, int output) {
        auto expected = PresetJson::object();
        Array<var> outputs, mappings;
        for (const auto& id : *PresetJson::property(state, "outputs").getArray()) {
            if (int(id) != output) {
                outputs.add(id);
            }
        }
        for (const auto& mapping : *PresetJson::property(state, "mappings").getArray()) {
            if (PresetJson::intProperty(mapping, "out") != output) {
                mappings.add(mapping);
            }
        }
        expected->setProperty("inputs", PresetJson::property(state, "inputs"));
        expected->setProperty("outputs", var(outputs));
        expected->setProperty("mappings", var(mappings));
        expected->setProperty("utilities", PresetJson::property(state, "utilities"));
        return PresetJson::toVar(expected);
    }

    void exerciseLayerEvents(Matrix& panel, ModulationService& service, PresetJson::Object& steps) {
        panel.initializeDefaults();
        const var before = panel.writeJSON();
        service.layerAdded(LayerGroups::GroupTime, 0);
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(before));
        service.layerRemoved(LayerGroups::GroupTime, 0);
        const var removed = panel.writeJSON();
        REQUIRE(JSON::toString(removed) == JSON::toString(withoutOutput(before, Matrix::TimeSurfId)));
        capture(steps, "layers/remove-existing-slot", removed);
        service.layerRemoved(LayerGroups::GroupTime, 0);
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(removed));
        // The mesh slot still exists: this exercises matrix events, not a mesh mutation workflow.
        service.layerAdded(LayerGroups::GroupTime, 0);
        panel.refreshPresentation();
        const var restored = panel.writeJSON();
        REQUIRE(JSON::toString(withoutOutput(restored, Matrix::TimeSurfId)) == JSON::toString(removed));
        REQUIRE(panel.getOutputs().getLast().id == Matrix::TimeSurfId);
        REQUIRE(panel.getMappings().size() == PresetJson::property(removed, "mappings").getArray()->size() + 3);
        requireAssignment(panel, Matrix::TimeSurfId, Matrix::YellowDim, Matrix::VoiceTime);
        requireAssignment(panel, Matrix::TimeSurfId, Matrix::RedDim, Matrix::KeyScale);
        requireAssignment(panel, Matrix::TimeSurfId, Matrix::BlueDim, Matrix::ModWheel);
        capture(steps, "layers/readd-default-wiring-at-end", restored);
        service.layerAdded(LayerGroups::GroupTime, 0);
        service.layerAdded(LayerGroups::GroupTime, -1);
        service.layerAdded(LayerGroups::GroupGuideCurve, 0);
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(restored));
        capture(steps, "layers/repeated-and-unmapped-add", panel.writeJSON());
    }

    void exerciseAliases(Matrix& panel, PresetJson::Object& steps) {
        const int bases[] = { Matrix::TimeSurfId, Matrix::HarmMagId, Matrix::HarmPhsId,
                              Matrix::VolEnvId, Matrix::PitchEnvId, Matrix::ScratchEnvId };
        const int groups[] = { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase,
                               LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch };
        Array<var> decodings;
        for (int index = 0; index < numElementsInArray(bases); ++index) {
            for (int output : { bases[index], bases[index] + 1 }) {
                const auto decoded = panel.toLayerIndex(output);
                REQUIRE(decoded.groupId == groups[index]);
                REQUIRE(decoded.layerIdx == 0);
                auto entry = PresetJson::object();
                entry->setProperty("output", output);
                entry->setProperty("group", decoded.groupId);
                entry->setProperty("layer", decoded.layerIdx);
                decodings.add(PresetJson::toVar(entry));
            }
        }
        const int invalidOutputs[] = { Matrix::SetAllId, Matrix::TimeSurfId - 1, Matrix::NextId };
        for (int output : invalidOutputs) {
            REQUIRE_FALSE(panel.toLayerIndex(output).isNotNull());
        }
        steps->setProperty("aliases/decoded-boundaries", var(decodings));
    }

    void exerciseAliasLoad(Matrix& panel, PresetJson::Object& steps) {
        var aliased = panel.writeJSON();
        for (auto& id : *aliased.getDynamicObject()->getProperty("outputs").getArray()) {
            if (int(id) == Matrix::TimeSurfId) {
                id = Matrix::TimeSurfId + 1;
            }
        }
        for (auto& mapping : *aliased.getDynamicObject()->getProperty("mappings").getArray()) {
            if (PresetJson::intProperty(mapping, "out") == Matrix::TimeSurfId) {
                mapping.getDynamicObject()->setProperty("out", Matrix::TimeSurfId + 1);
            }
        }
        REQUIRE(panel.readJSON(aliased));
        REQUIRE(JSON::toString(panel.writeJSON()) == JSON::toString(aliased));
        capture(steps, "aliases/load-preserves-raw-ids-and-order", panel.writeJSON());
    }
}

TEST_CASE("Legacy modulation sequences provide an independent extraction proof", "[cycle][modulation-proof]") {
    auto steps = PresetJson::object();
    for (const char* preset : { "SimpleBass.cyc", "Cello.cyc", "old/pierce.cyc" }) {
        capturePreset(steps, preset);
    }
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& panel = repo.get<Matrix>("ModMatrixPanel");
    exerciseUtilities(panel, steps);
    exerciseEdits(panel, steps);
    exerciseLayerEvents(panel, repo.get<ModulationService>("ModulationService"), steps);
    exerciseAliases(panel, steps);
    exerciseAliasLoad(panel, steps);
    const char* path = std::getenv("AMARANTH_MODULATION_PROOF");
    if (path != nullptr && path[0] != '\0') {
        auto proof = PresetJson::object();
        proof->setProperty("steps", PresetJson::toVar(steps));
        INFO("modulation proof output=" << path);
        REQUIRE(File(String::fromUTF8(path)).replaceWithText(JSON::toString(PresetJson::toVar(proof))));
    }
}
