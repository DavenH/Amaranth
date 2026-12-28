#pragma once

#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "Graph/GraphSerializer.h"

namespace CycleV2 {

inline juce::File audioPresetFile(const juce::String& name) {
    const auto file = juce::File(CYCLE_V2_SOURCE_DIR)
            .getChildFile("tests/fixtures/presets")
            .getChildFile(name + ".cyclegraph");
    INFO(file.getFullPathName());
    REQUIRE(file.existsAsFile());
    return file;
}

inline NodeGraph loadAudioPreset(const juce::String& name) {
    INFO(name);
    auto loaded = GraphSerializer().loadJsonString(audioPresetFile(name).loadFileAsString());
    INFO((loaded.issues.empty() ? juce::String() : loaded.issues.front().message));
    REQUIRE(loaded.succeeded());
    return std::move(loaded.graph);
}

}
