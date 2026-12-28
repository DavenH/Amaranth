#pragma once

#include <array>
#include <cstring>
#include <optional>
#include <vector>

#include "OriginalTimePointDrag.h"

namespace OriginalTimeSelectionTransform {

struct Capture {
    std::vector<OriginalTimePointDrag::Values> vertices;
    std::vector<int> selected;
    std::vector<OriginalTimePointDrag::Frame> frames;
    juce::Rectangle<int> marquee;
    juce::Rectangle<int> finalSelection;
    std::vector<Vertex2> corners;
    std::vector<Vertex2> pivots;
    juce::Rectangle<float> grip;
    std::vector<float> waveform;
    std::array<float, 18> morph {};
    std::array<bool, 5> reduced {};
    int seed {};
    std::vector<std::vector<float>> columns;
};

inline juce::File file(const juce::String& name) {
    return juce::File(juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SELECTION_ORIGINAL_DIR", {}))
            .getChildFile(name + ".bin");
}

// Local C1 capsules retain exact machine arithmetic without platform goldens.
inline std::optional<Capture> read(const juce::String& name) {
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SELECTION_ORIGINAL_DIR", {}).isEmpty()) {
        return std::nullopt;
    }
    INFO(file(name).getFullPathName());
    juce::MemoryBlock bytes;
    REQUIRE(file(name).loadFileAsData(bytes));
    juce::MemoryInputStream input(bytes, false);
    const auto integer = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 4);
        return input.readInt();
    };
    const auto scalar = [&] {
        const auto value = integer();
        float result {};
        std::memcpy(&result, &value, sizeof(result));
        return result;
    };
    const auto count = [&] {
        const int value = integer();
        REQUIRE(value >= 0);
        REQUIRE(value <= input.getNumBytesRemaining() / 4);
        return static_cast<std::size_t>(value);
    };
    REQUIRE(integer() == 1);
    Capture result;
    result.vertices.resize(count());
    for (auto& vertex : result.vertices) {
        for (auto& value : vertex) {
            value = scalar();
        }
    }
    result.selected.resize(count());
    for (auto& index : result.selected) {
        index = integer();
    }
    result.frames.resize(count());
    for (auto& frame : result.frames) {
        frame.index = integer();
        frame.origin.x = scalar();
        frame.origin.y = scalar();
        frame.lastValid.x = scalar();
        frame.lastValid.y = scalar();
    }
    for (auto* bounds : { &result.marquee, &result.finalSelection }) {
        const int x = integer();
        const int y = integer();
        const int width = integer();
        const int height = integer();
        *bounds = { x, y, width, height };
    }
    for (auto* points : { &result.corners, &result.pivots }) {
        points->resize(count());
        for (auto& point : *points) {
            point.x = scalar();
            point.y = scalar();
        }
    }
    const float x = scalar();
    const float y = scalar();
    const float width = scalar();
    const float height = scalar();
    result.grip = { x, y, width, height };
    result.waveform.resize(count());
    for (auto& value : result.waveform) {
        value = scalar();
    }
    for (auto& value : result.morph) {
        value = scalar();
    }
    for (auto& value : result.reduced) {
        value = integer() != 0;
    }
    result.seed = integer();
    result.columns.resize(count());
    for (auto& column : result.columns) {
        column.resize(count());
        for (auto& value : column) {
            value = scalar();
        }
    }
    REQUIRE(input.getNumBytesRemaining() == 0);
    return result;
}

inline void requirePayload(const juce::String& name, const void* actual, std::size_t size) {
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SELECTION_ORIGINAL_DIR", {}).isEmpty()) {
        return;
    }
    INFO(file(name).getFullPathName());
    juce::MemoryBlock expected;
    REQUIRE(file(name).loadFileAsData(expected));
    REQUIRE(expected.getSize() == size);
    const auto* current = static_cast<const char*>(actual);
    const auto* old = static_cast<const char*>(expected.getData());
    for (std::size_t offset = 0; offset < size; offset += sizeof(float)) {
        if (std::memcmp(current + offset, old + offset, sizeof(float)) != 0) {
            CAPTURE(offset);
            FAIL("Extracted C1 Time selection differs from its frozen original capsule");
        }
    }
}

}
