#include <catch2/catch_test_macros.hpp>

#include "Support/EnvelopeConstructionProof.h"

namespace {
    void writeCapture(const juce::var& proof) {
        const auto output = juce::SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_CONSTRUCTION_WRITE", {});
        if (output.isEmpty()) {
            return;
        }
        const juce::File file(output);
        const auto scratch = juce::File(CYCLE_SOURCE_DIR).getParentDirectory().getChildFile("build");
        REQUIRE(file.isAChildOf(scratch));
        REQUIRE(file.getParentDirectory().isDirectory());
        REQUIRE_FALSE(file.exists());
        const auto baseline = juce::SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE", {});
        REQUIRE((baseline.isEmpty() || file != juce::File(baseline)));
        REQUIRE(file.replaceWithText(juce::JSON::toString(proof, true)));
    }

    void compareCapture(const juce::var& actual, const juce::var& expected) {
        for (const char* key : { "schema", "floatEncoding", "diagnosticsEnabled", "harnessSeedLayout",
                                 "minimumLineLengthBits", "scope", "observationLimits" }) {
            INFO("construction proof field=" << key);
            REQUIRE(juce::JSON::toString(PresetJson::property(actual, key))
                    == juce::JSON::toString(PresetJson::property(expected, key)));
        }
        const auto observed = PresetJson::property(actual, "phases");
        const auto frozen = PresetJson::property(expected, "phases");
        REQUIRE(observed.isArray());
        REQUIRE(frozen.isArray());
        REQUIRE(observed.getArray()->size() == frozen.getArray()->size());
        for (int index = 0; index < observed.getArray()->size(); ++index) {
            const auto& phase = observed.getArray()->getReference(index);
            INFO("construction proof phase=" << PresetJson::stringProperty(phase, "name").toStdString());
            REQUIRE(juce::JSON::toString(phase) == juce::JSON::toString(frozen.getArray()->getReference(index)));
        }
    }
}

TEST_CASE("Capture original envelope defaults and real interactor construction paths",
          "[.][cycle][envelope-construction-capture]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Original construction proof requires AMARANTH_ENABLE_MESH_DIAGNOSTICS=ON");
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_CONSTRUCTION_WRITE", {});
    if (output.isEmpty()) {
        SKIP("Use CaptureEnvelopeConstructionProof.py capture to create exclusive original evidence");
    }
    writeCapture(EnvelopeConstructionProof::capture());
}

TEST_CASE("Envelope construction matches the independently frozen original",
          "[.][cycle][envelope-construction-parity]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Construction parity requires AMARANTH_ENABLE_MESH_DIAGNOSTICS=ON");
    }
    const auto path = juce::SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE", {});
    if (path.isEmpty()) {
        SKIP("Set AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE to the genuine frozen original capture");
    }
    const juce::File file(path);
    REQUIRE(file.existsAsFile());
    const auto expected = juce::JSON::parse(file);
    REQUIRE(expected.isObject());
    const auto actual = EnvelopeConstructionProof::capture();
    compareCapture(actual, expected);
    writeCapture(actual);
}
