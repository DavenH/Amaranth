#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

namespace OriginalTimePointDrag {

using Values = std::array<float, Vertex::numElements>;

struct Frame {
    int index {};
    Vertex2 origin;
    Vertex2 lastValid;
};

struct Column {
    float x {};
    float power {};
    int latency {};
    int key {};
    std::vector<float> samples;
};

struct Capture {
    std::vector<Values> vertices;
    // XY, horizontal, all, selected; original order and aliases are retained.
    std::array<std::vector<Frame>, 4> frames;
    std::vector<float> waveform;
    // Time/Red/Blue, each raw/interaction/graphic current+target.
    std::array<float, 18> morph {};
    // Raw, Time, Envelope, FFT, FX; these are actual flags, not pre-hook counts.
    std::array<bool, 5> reduced {};
    std::vector<Column> columns;
};

inline std::uint32_t bits(float value) {
    std::uint32_t result {};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

// Certified Cello gesture capsule: seed 713, 600x260 drawable, 58 canonical
// columns, and EQ explicitly bypassed. Routed Qt tests retain the saved EQ.
// Machine-local output avoids imposing one IPP/Accelerate golden hash.
inline std::optional<Capture> read(const juce::String& name) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DRAG_ORIGINAL_DIR", {});
    if (directory.isEmpty()) {
        return std::nullopt;
    }
    const auto file = juce::File(directory).getChildFile(name + ".bin");
    INFO(file.getFullPathName());
    juce::MemoryBlock bytes;
    REQUIRE(file.loadFileAsData(bytes));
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
    REQUIRE(integer() == 2);
    Capture result;
    result.vertices.resize(count());
    for (auto& vertex : result.vertices) {
        for (auto& value : vertex) {
            value = scalar();
        }
    }
    for (auto& frames : result.frames) {
        frames.resize(count());
        for (auto& frame : frames) {
            frame.index = integer();
            frame.origin.x = scalar();
            frame.origin.y = scalar();
            frame.lastValid.x = scalar();
            frame.lastValid.y = scalar();
        }
    }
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
    result.columns.resize(count());
    for (auto& column : result.columns) {
        column.samples.resize(count());
        column.x = scalar();
        column.power = scalar();
        column.latency = integer();
        column.key = integer();
        for (auto& value : column.samples) {
            value = scalar();
        }
    }
    REQUIRE(input.getNumBytesRemaining() == 0);
    return result;
}

inline void requirePayload(const juce::String& name, const void* actual, std::size_t size) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DRAG_ORIGINAL_DIR", {});
    if (directory.isEmpty()) {
        return;
    }
    juce::MemoryBlock expected;
    const auto file = juce::File(directory).getChildFile(name + ".bin");
    INFO(file.getFullPathName());
    REQUIRE(file.loadFileAsData(expected));
    REQUIRE(size == expected.getSize());
    const auto* currentBytes = static_cast<const unsigned char*>(actual);
    const auto* oldBytes = static_cast<const unsigned char*>(expected.getData());
    for (std::size_t offset = 0; offset < size; offset += sizeof(std::uint32_t)) {
        std::uint32_t current {}, old {};
        std::memcpy(&current, currentBytes + offset, sizeof(current));
        std::memcpy(&old, oldBytes + offset, sizeof(old));
        if (current != old) {
            float currentValue {}, oldValue {};
            std::memcpy(&currentValue, &current, sizeof(currentValue));
            std::memcpy(&oldValue, &old, sizeof(oldValue));
            CAPTURE(offset, current, old, currentValue, oldValue);
            FAIL("C1 Time drag differs from its frozen original numeric payload");
        }
    }
}

inline void requireScalar(float actual, float expected) {
    if (bits(actual) != bits(expected)) {
        CAPTURE(actual, expected, bits(actual), bits(expected));
        FAIL("Native Time point drag differs from the certified original float bits");
    }
}

inline void requireVertices(const Mesh& mesh, const std::vector<Values>& expected) {
    REQUIRE(mesh.getVerts().size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            INFO("Vertex=" << index << " dimension=" << dimension);
            requireScalar(mesh.getVerts()[index]->values[dimension], expected[index][dimension]);
        }
    }
}

inline void requireWaveform(const Rasterization::SnapshotView& snapshot, const std::vector<float>& expected) {
    REQUIRE(snapshot.waveX().size() + snapshot.waveY().size() == static_cast<int>(expected.size()));
    std::size_t offset {};
    for (const auto buffer : { snapshot.waveX(), snapshot.waveY() }) {
        for (int index = 0; index < buffer.size(); ++index) {
            INFO("Waveform value=" << offset);
            requireScalar(buffer[index], expected[offset++]);
        }
    }
}

}
