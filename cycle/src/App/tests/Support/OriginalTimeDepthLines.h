#pragma once

#include <cstdint>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Obj/Color.h>
#include <UI/Presentation/ViewportGeometry.h>

namespace OriginalTimeDepthLines {

enum class Kind : std::uint32_t { Line = 1, Gradient = 2, Strip = 3, Point = 4 };

struct Command {
    Kind kind;
    bool scale {};
    float width {};
    Color first;
    Color last;
    std::vector<Vertex2> positions;
};

inline std::uint32_t bits(float value) {
    std::uint32_t result {};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

// Frozen actual-C1 payloads are optional machine-local evidence, not a
// platform-specific golden hash imposed on every supported arithmetic backend.
inline std::optional<std::vector<Command>> read(const char* name) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DEPTH_ORIGINAL_DIR", {});
    if (directory.isEmpty()) {
        return std::nullopt;
    }
    const auto file = juce::File(directory).getChildFile(juce::String(name) + ".bin");
    INFO(file.getFullPathName());
    juce::MemoryBlock bytes;
    REQUIRE(file.loadFileAsData(bytes));
    juce::MemoryInputStream input(bytes, false);
    const auto word = [&] {
        REQUIRE(input.getNumBytesRemaining() >= 4);
        return static_cast<std::uint32_t>(input.readInt());
    };
    const auto scalar = [&] {
        const auto value = word();
        float result {};
        std::memcpy(&result, &value, sizeof(result));
        return result;
    };
    REQUIRE(word() == 1);
    const auto count = word();
    REQUIRE(count <= static_cast<std::uint32_t>(input.getNumBytesRemaining() / 48));
    std::vector<Command> result;
    result.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        Command command;
        const auto kind = word();
        REQUIRE(kind >= 1);
        REQUIRE(kind <= 4);
        command.kind = static_cast<Kind>(kind);
        command.scale = word() != 0;
        command.width = scalar();
        for (auto* colour : { &command.first, &command.last }) {
            for (int channel = 0; channel < 4; ++channel) {
                colour->v[channel] = scalar();
            }
        }
        const auto size = word();
        REQUIRE(size <= static_cast<std::uint32_t>(input.getNumBytesRemaining() / 8));
        command.positions.reserve(size);
        for (std::uint32_t point = 0; point < size; ++point) {
            const float x = scalar();
            const float y = scalar();
            command.positions.emplace_back(x, y);
        }
        result.push_back(std::move(command));
    }
    REQUIRE(input.getNumBytesRemaining() == 0);
    return result;
}

// Only existing viewport arithmetic normalizes the old GL scale=true boundary.
// Do not call DepthLinePresentation::project here: that is the implementation
// under comparison. Preserve dense Buffer versus scalar primitive rounding.
inline std::vector<Command> projected(std::vector<Command> commands,
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    for (auto& command : commands) {
        if (!command.scale) {
            continue;
        }
        if (command.kind == Kind::Strip) {
            std::vector<float> x;
            std::vector<float> y;
            for (const auto& position : command.positions) {
                x.push_back(position.x);
                y.push_back(position.y);
            }
            ViewportGeometry::scaleX({ x.data(), static_cast<int>(x.size()) }, bounds, zoom);
            ViewportGeometry::scaleY({ y.data(), static_cast<int>(y.size()) }, bounds, zoom);
            for (std::size_t index = 0; index < command.positions.size(); ++index) {
                command.positions[index] = { x[index], y[index] };
            }
        } else {
            for (auto& position : command.positions) {
                position.x = ViewportGeometry::scaleX(position.x, bounds, zoom);
                position.y = ViewportGeometry::scaleY(position.y, bounds, zoom);
            }
        }
        command.scale = false;
    }
    return commands;
}

inline void requireScalar(float actual, float expected) {
    if (bits(actual) != bits(expected)) {
        CAPTURE(actual, expected, bits(actual), bits(expected));
        FAIL("Depth submission differs from the frozen original scalar");
    }
}

inline void requireEqual(const std::vector<Command>& actual, const std::vector<Command>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        CAPTURE(index);
        const auto& a = actual[index];
        const auto& b = expected[index];
        REQUIRE(a.kind == b.kind);
        REQUIRE(a.scale == b.scale);
        requireScalar(a.width, b.width);
        for (int channel = 0; channel < 4; ++channel) {
            requireScalar(a.first.v[channel], b.first.v[channel]);
            requireScalar(a.last.v[channel], b.last.v[channel]);
        }
        REQUIRE(a.positions.size() == b.positions.size());
        for (std::size_t point = 0; point < a.positions.size(); ++point) {
            CAPTURE(point);
            requireScalar(a.positions[point].x, b.positions[point].x);
            requireScalar(a.positions[point].y, b.positions[point].y);
        }
    }
}

}
