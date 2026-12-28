#pragma once

#include <array>

#include <catch2/catch_test_macros.hpp>

#include <Algo/ConvReverb.h>
#include <App/Doc/PresetJson.h>
#include <Array/ScopedAlloc.h>

#include "IrModellerTestSupport.h"

// The shared import correction changes only five frozen phases' graphical
// samples. All other fields and phases retain the independent original oracle.
namespace IrImportGraphicReference {

inline constexpr std::array<const char*, 3> xmlNames {
    "wave/xml-load-without-knobs", "wave/xml-missing-file-retains-wave",
    "wave/xml-false-loaded-flag-retains-wave"
};

inline void replacePayload(juce::var destination, const juce::var& frozen) {
    REQUIRE(destination.getDynamicObject() != nullptr);
    REQUIRE(frozen.getDynamicObject() != nullptr);
    REQUIRE(PresetJson::intProperty(destination, "samples") == PresetJson::intProperty(frozen, "samples"));
    destination.getDynamicObject()->setProperty("nativeFloat32", PresetJson::property(frozen, "nativeFloat32"));
}

inline void initializeXmlConvolver(BlockConvolver& convolver, const juce::var& original) {
    const auto refreshed = PresetJson::property(original, "wave/mono-refreshed");
    const auto state = PresetJson::property(refreshed, "beforeAudio");
    const auto frozen = PresetJson::property(state, "graphicFiltered");
    const int count = PresetJson::intProperty(frozen, "samples");
    juce::MemoryBlock bytes;
    REQUIRE(bytes.fromBase64Encoding(PresetJson::stringProperty(frozen, "nativeFloat32")));
    REQUIRE(bytes.getSize() == static_cast<size_t>(count) * sizeof(float));
    REQUIRE(count > 0);
    ScopedAlloc<float> impulse(count);
    Buffer<float>(static_cast<float*>(bytes.getData()), count).copyTo(impulse);
    convolver.init(128, impulse);
}

inline std::array<juce::var, 3> xmlGraphicOutputs(const juce::var& original) {
    BlockConvolver convolver;
    initializeXmlConvolver(convolver, original);
    std::array<juce::var, 3> result;
    ScopedAlloc<float> input(128);
    for (size_t index = 0; index < result.size(); ++index) {
        const auto phase = PresetJson::property(original, xmlNames[index]);
        const auto state = PresetJson::property(phase, "afterAudio");
        const float postamp = float(PresetJson::doubleProperty(state, "postampTarget"));
        juce::Array<juce::var> output;
        for (int block = 0; block < 2; ++block) {
            input.ramp().add(-0.5f);
            convolver.process(input, input);
            input.mul(postamp);
            output.add(IrModellerTestSupport::floatBytes(input));
        }
        result[index] = juce::var(output);
    }
    return result;
}

inline juce::var qualifiedPhase(const juce::var& original, const juce::String& name,
                               const juce::String& graphicReference, const juce::var& output) {
    auto phase = PresetJson::property(original, name).clone();
    const auto refreshed = PresetJson::property(original, graphicReference);
    REQUIRE(phase.getDynamicObject() != nullptr);
    REQUIRE(refreshed.getDynamicObject() != nullptr);
    for (const char* stage : { "beforeAudio", "afterAudio", "afterGraphics" }) {
        const auto destination = PresetJson::property(phase, stage);
        const auto source = PresetJson::property(refreshed, stage);
        for (const char* field : { "graphicRaw", "graphicFiltered" }) {
            replacePayload(PresetJson::property(destination, field), PresetJson::property(source, field));
        }
    }
    auto* destination = PresetJson::property(phase, "graphicOutput").getArray();
    const auto* source = output.getArray();
    REQUIRE(destination != nullptr);
    REQUIRE(source != nullptr);
    REQUIRE(destination->size() == source->size());
    for (int block = 0; block < destination->size(); ++block) {
        replacePayload(destination->getReference(block), source->getReference(block));
    }
    return phase;
}

inline juce::var qualifiedProof(const juce::var& original) {
    REQUIRE(original.getDynamicObject() != nullptr);
    auto result = PresetJson::object();
    const auto& phases = original.getDynamicObject()->getProperties();
    for (int index = 0; index < phases.size(); ++index) {
        result->setProperty(phases.getName(index), phases.getValueAt(index));
    }
    const char* refreshedNames[][2] {
        { "wave/mono-import-before-explicit-refresh", "wave/mono-refreshed" },
        { "wave/json-load-keeps-persisted-path-distinct", "wave/json-load-refreshed" }
    };
    for (const auto& names : refreshedNames) {
        const auto refreshed = PresetJson::property(original, names[1]);
        result->setProperty(names[0], qualifiedPhase(original, names[0], names[1],
                PresetJson::property(refreshed, "graphicOutput")));
    }
    const auto xmlOutput = xmlGraphicOutputs(original);
    for (size_t index = 0; index < xmlOutput.size(); ++index) {
        result->setProperty(xmlNames[index], qualifiedPhase(original, xmlNames[index],
                "wave/mono-refreshed", xmlOutput[index]));
    }
    return PresetJson::toVar(result);
}

}
