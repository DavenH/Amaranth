#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/VertCube.h>
#include <Curve/Mesh/Vertex2.h>

namespace OriginalTimePointCreation {

using Values = std::array<float, Vertex::numElements>;

struct Point {
    int id {};
    Values values;
    std::vector<int> owners;
};

struct Cube {
    int id {};
    std::array<int, VertCube::numVerts> points;
    std::array<int, Vertex::numElements> channels;
    Values gains;
};

struct Frame {
    int id {};
    Vertex2 origin;
    Vertex2 lastValid;
};

struct Normalized {
    int id {};
    float before {};
    float after {};
};

struct Capture {
    std::vector<Point> points;
    std::vector<Cube> cubes;
    int currentPoint {};
    int currentCube {};
    std::vector<int> selected;
    std::array<std::vector<Frame>, 4> frames;
    std::vector<Normalized> normalized;
    std::array<Vertex2, 2> pointer;
    std::array<float, 18> morph;
    std::array<float, 9> insertionBox;
    int seed {};
    std::array<bool, 5> reduced;
    std::array<std::vector<float>, 2> raw;
    std::vector<std::vector<float>> columns;
    std::array<std::array<std::uint64_t, 3>, 5> updates;
    std::array<std::uint64_t, 7> work;
    bool dirty {};
    bool undo {};
    bool redo {};
};

// Literal payload reader shared by the creation and embedding deletion schema.
inline Capture readPayload(juce::MemoryInputStream& input) {
    const auto integer = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 4);
        return input.readInt();
    };
    const auto scalar = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 4);
        return input.readFloat();
    };
    const auto count = [&] {
        const auto size = integer();
        REQUIRE(size >= 0);
        REQUIRE(size <= input.getNumBytesRemaining() / 4);
        return static_cast<std::size_t>(size);
    };
    const auto boolean = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 1);
        return input.readBool();
    };
    const auto counter = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 8);
        return static_cast<std::uint64_t>(input.readInt64());
    };
    REQUIRE(integer() == 1);
    Capture result;
    result.points.resize(count());
    for (auto& point : result.points) {
        point.id = integer();
        for (auto& value : point.values) {
            value = scalar();
        }
        point.owners.resize(count());
        for (auto& owner : point.owners) {
            owner = integer();
        }
    }
    result.cubes.resize(count());
    for (auto& cube : result.cubes) {
        cube.id = integer();
        for (auto& point : cube.points) {
            point = integer();
        }
        for (std::size_t dimension = 0; dimension < cube.channels.size(); ++dimension) {
            cube.channels[dimension] = integer();
            cube.gains[dimension] = scalar();
        }
    }
    result.currentPoint = integer();
    result.currentCube = integer();
    result.selected.resize(count());
    for (auto& selected : result.selected) {
        selected = integer();
    }
    for (auto& frames : result.frames) {
        frames.resize(count());
        for (auto& frame : frames) {
            frame.id = integer();
            frame.origin.x = scalar();
            frame.origin.y = scalar();
            frame.lastValid.x = scalar();
            frame.lastValid.y = scalar();
        }
    }
    result.normalized.resize(count());
    for (auto& normalized : result.normalized) {
        normalized = { integer(), scalar(), scalar() };
    }
    for (auto& pointer : result.pointer) {
        pointer.x = scalar();
        pointer.y = scalar();
    }
    for (auto& value : result.morph) {
        value = scalar();
    }
    for (auto& value : result.insertionBox) {
        value = scalar();
    }
    result.seed = integer();
    for (auto& reduced : result.reduced) {
        reduced = boolean();
    }
    for (auto& row : result.raw) {
        row.resize(count());
        for (auto& value : row) {
            value = scalar();
        }
    }
    result.columns.resize(count());
    for (auto& column : result.columns) {
        column.resize(count());
        for (auto& value : column) {
            value = scalar();
        }
    }
    for (auto& stage : result.updates) {
        for (auto& value : stage) {
            value = counter();
        }
    }
    for (auto& value : result.work) {
        value = counter();
    }
    result.dirty = boolean();
    result.undo = boolean();
    result.redo = boolean();
    return result;
}

// IDs retain original allocation identity while storage is absent during undo.
inline std::optional<Capture> read(const juce::String& phase) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_CREATE_ORIGINAL_DIR", {});
    if (directory.isEmpty()) {
        return std::nullopt;
    }
    const auto file = juce::File(directory).getChildFile(phase + ".bin");
    INFO(file.getFullPathName());
    juce::MemoryBlock bytes;
    REQUIRE(file.loadFileAsData(bytes));
    juce::MemoryInputStream input(bytes, false);
    auto result = readPayload(input);
    REQUIRE(input.isExhausted());
    return result;
}

}
