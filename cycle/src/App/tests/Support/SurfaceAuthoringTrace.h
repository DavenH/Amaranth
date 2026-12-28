#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <Curve/Mesh/Vertex2.h>
#include <Obj/Color.h>

namespace SurfaceAuthoringTrace {

enum class Kind { Begin, End, Line, Gradient, Strip, Points, Rectangle, Fill, Texture, Width, Smoothing };

struct Command {
    Kind kind;
    bool scale {};
    bool lineSmoothing {};
    float width { 1.f };
    float pointSize {};
    Color first;
    Color last;
    std::vector<Vertex2> positions;
    int textureRole {};
    juce::Rectangle<float> target;
    juce::Rectangle<float> source;
};

struct Facts {
    int domain {}, group {}, primary {}, stage {}, drawScales {}, hoverOnly {}, pointSizeScale {};
    int xDimension {}, yDimension {}, hiddenDimensions {}, wraps {};
    int outerWidth {}, innerWidth {}, envelopeResolution {}, timeColumns {}, frequencyColumns {};
    int width {}, height {}, paddingLeft {}, paddingRight {}, verticalPadding {};
    int scratchChannel {}, scratchApplicable {}, speedApplicable {}, mouseOver {};
};

struct Coordinate {
    float current {}, target {}, depth {};
};
using Morph = std::array<Coordinate, 3>;

struct VertexRecord {
    std::array<float, 6> values {};
    std::vector<int> owners;
};
struct CubeRecord {
    std::array<int, 8> corners {};
    std::array<int, 6> guideChannels {};
};
struct MeshRecord {
    std::vector<VertexRecord> vertices;
    std::vector<CubeRecord> cubes;
};
struct Pair {
    Vertex2 position;
    int cube {};
    bool pole {}, wrapped {};
};
struct Frame {
    int vertex {};
    Vertex2 origin;
    Vertex2 lastValid;
};
struct Interaction {
    int vertex {}, cube {}, intercept {}, free {}, mouseOver {}, simpleRepaint {};
    Vertex2 mouse;
    Vertex2 lastMouse;
    std::vector<int> selected;
    std::vector<Frame> frames;
};
struct RawContext {
    int seed {}, detailReduced {};
    Morph morph;
};
struct Work {
    std::int64_t updates {}, reductions {}, restores {};
};
struct Copies {
    std::int64_t vertices {}, owners {}, deepMesh {}, json {}, xml {};
};
struct Trace {
    Facts facts;
    std::vector<int> hidden;
    std::array<float, 4> zoom {};
    Morph ownerMorph;
    Morph adjustedMorph;
    float voiceLength {};
    // Waveshaper, IR, Delay, Reverb, Unison, Equalizer.
    std::array<int, 6> effects {};
    // Time, Magnitude, Phase; canonical details: Time, Envelope, FFT, FX.
    std::array<RawContext, 3> raw;
    std::array<int, 4> canonicalDetails {};
    bool scratchSharesCanonical {};
    std::vector<float> scratch;
    MeshRecord mesh;
    std::vector<Pair> pairs;
    Interaction surface;
    Interaction opposite;
    std::vector<Command> commands;
    // Raw Time/Magnitude/Phase, canonical Time/Envelope/FFT/FX.
    std::array<Work, 7> work;
    std::int64_t guidePreparations {}, guideWaveformPreparations {};
    Copies copies;
};
struct RawIntercept {
    Vertex2 position;
    float sharpness {};
    int cube {};
};
struct Preview {
    int event {}, group {};
    bool tokenValid {};
    juce::String candidateFile;
    int durableVertices {}, durableCubes {};
    // -1 missing, 0 durable, 1 candidate. IDs enumerate durable then candidate.
    int effectiveRole {}, rawRole {};
    MeshRecord candidate;
    bool sampleable {};
    int zeroIndex {}, oneIndex {}, padding {};
    bool wraps {};
    std::vector<RawIntercept> intercepts;
    std::vector<float> x;
    std::vector<float> y;
};

namespace Detail {

inline void require(bool accepted, const char* message) {
    if (!accepted) {
        throw std::runtime_error(message);
    }
}

class Reader {
public:
    explicit Reader(const juce::MemoryBlock& bytes) : input(bytes, false) {}

    int integer() {
        require(input.getNumBytesRemaining() >= 4, "Truncated surface trace integer");
        return input.readInt();
    }
    std::int64_t wide() {
        require(input.getNumBytesRemaining() >= 8, "Truncated surface trace counter");
        return input.readInt64();
    }
    float scalar() {
        require(input.getNumBytesRemaining() >= 4, "Truncated surface trace scalar");
        return input.readFloat();
    }
    bool readBoolean() {
        const int value = integer();
        require(value == 0 || value == 1, "Invalid surface trace flag");
        return value != 0;
    }
    int count(int minimumBytes, int tail = 0) {
        const int value = integer();
        require(value >= 0 && value <= 1048576, "Unbounded surface trace count");
        require(input.getNumBytesRemaining() >= tail, "Truncated surface trace tail");
        require(value <= (input.getNumBytesRemaining() - tail) / minimumBytes, "Truncated surface trace array");
        return value;
    }
    Vertex2 point() {
        const float x = scalar();
        const float y = scalar();
        return { x, y };
    }
    juce::Rectangle<float> rectangle() {
        const float x = scalar();
        const float y = scalar();
        const float width = scalar();
        const float height = scalar();
        return { x, y, width, height };
    }
    juce::String string() {
        std::string bytes;
        while (bytes.size() < 4096) {
            require(input.getNumBytesRemaining() > 0, "Truncated surface trace string");
            const auto value = input.readByte();
            if (value == 0) {
                return juce::String::fromUTF8(bytes.data(), int(bytes.size()));
            }
            bytes.push_back(value);
        }
        throw std::runtime_error("Unbounded surface trace string");
    }
    std::vector<float> scalars(int tail = 0) {
        std::vector<float> result(static_cast<std::size_t>(count(4, tail)));
        for (auto& value : result) {
            value = scalar();
        }
        return result;
    }
    void finish() { require(input.getNumBytesRemaining() == 0, "Trailing surface trace bytes"); }

private:
    juce::MemoryInputStream input;
};

inline Morph morph(Reader& reader) {
    Morph result;
    for (auto& coordinate : result) {
        coordinate.current = reader.scalar();
        coordinate.target = reader.scalar();
        coordinate.depth = reader.scalar();
    }
    return result;
}

inline MeshRecord mesh(Reader& reader, int tail) {
    MeshRecord result;
    result.vertices.resize(static_cast<std::size_t>(reader.count(28, 4 + tail)));
    for (auto& vertex : result.vertices) {
        for (auto& value : vertex.values) {
            value = reader.scalar();
        }
        vertex.owners.resize(static_cast<std::size_t>(reader.count(4, 4 + tail)));
        for (auto& owner : vertex.owners) {
            owner = reader.integer();
        }
    }
    result.cubes.resize(static_cast<std::size_t>(reader.count(56, tail)));
    for (auto& cube : result.cubes) {
        for (auto& corner : cube.corners) {
            corner = reader.integer();
        }
        for (auto& channel : cube.guideChannels) {
            channel = reader.integer();
        }
    }
    return result;
}

inline Interaction interaction(Reader& reader) {
    Interaction result;
    for (auto* value : { &result.vertex, &result.cube, &result.intercept, &result.free,
                         &result.mouseOver, &result.simpleRepaint }) {
        *value = reader.integer();
    }
    result.mouse = reader.point();
    result.lastMouse = reader.point();
    result.selected.resize(static_cast<std::size_t>(reader.count(4, 4)));
    for (auto& vertex : result.selected) {
        vertex = reader.integer();
    }
    result.frames.resize(static_cast<std::size_t>(reader.count(20)));
    for (auto& frame : result.frames) {
        frame.vertex = reader.integer();
        frame.origin = reader.point();
        frame.lastValid = reader.point();
    }
    return result;
}

inline juce::MemoryBlock load(const juce::File& file) {
    juce::MemoryBlock bytes;
    require(file.getSize() <= 64 * 1024 * 1024, "Unbounded surface trace file");
    if (!file.loadFileAsData(bytes)) {
        throw std::runtime_error("Cannot read surface trace: " + file.getFullPathName().toStdString());
    }
    return bytes;
}

}

inline Trace load(const juce::File& file) {
    const auto bytes = Detail::load(file);
    Detail::Reader reader(bytes);
    Detail::require(reader.integer() == 1, "Unsupported surface trace version");
    Trace result;
    auto& facts = result.facts;
    for (auto* value : { &facts.domain, &facts.group, &facts.primary, &facts.stage, &facts.drawScales,
            &facts.hoverOnly, &facts.pointSizeScale, &facts.xDimension, &facts.yDimension, &facts.hiddenDimensions,
            &facts.wraps, &facts.outerWidth, &facts.innerWidth, &facts.envelopeResolution, &facts.timeColumns,
            &facts.frequencyColumns, &facts.width, &facts.height, &facts.paddingLeft, &facts.paddingRight,
            &facts.verticalPadding, &facts.scratchChannel, &facts.scratchApplicable, &facts.speedApplicable,
            &facts.mouseOver }) {
        *value = reader.integer();
    }
    Detail::require(facts.hiddenDimensions >= 0 && facts.hiddenDimensions <= 6, "Invalid surface hidden dimension count");
    result.hidden.resize(static_cast<std::size_t>(facts.hiddenDimensions));
    for (auto& hidden : result.hidden) {
        hidden = reader.integer();
    }
    for (auto& value : result.zoom) {
        value = reader.scalar();
    }
    result.ownerMorph = Detail::morph(reader);
    result.adjustedMorph = Detail::morph(reader);
    result.voiceLength = reader.scalar();
    for (auto& effect : result.effects) {
        effect = reader.integer();
    }
    for (auto& raw : result.raw) {
        raw.seed = reader.integer();
        raw.detailReduced = reader.integer();
        raw.morph = Detail::morph(reader);
    }
    for (auto& detail : result.canonicalDetails) {
        detail = reader.integer();
    }
    const int scratchCount = reader.count(4, 4);
    result.scratchSharesCanonical = reader.readBoolean();
    result.scratch.resize(static_cast<std::size_t>(scratchCount));
    for (auto& value : result.scratch) {
        value = reader.scalar();
    }
    constexpr int counterTail = (7 * 3 + 2 + 5) * 8;
    result.mesh = Detail::mesh(reader, 4 + 2 * 48 + 4 + counterTail);
    result.pairs.resize(static_cast<std::size_t>(reader.count(20, 2 * 48 + 4 + counterTail)));
    for (auto& pair : result.pairs) {
        pair.position = reader.point();
        pair.cube = reader.integer();
        pair.pole = reader.readBoolean();
        pair.wrapped = reader.readBoolean();
    }
    result.surface = Detail::interaction(reader);
    result.opposite = Detail::interaction(reader);
    result.commands.resize(static_cast<std::size_t>(reader.count(92, counterTail)));
    for (auto& command : result.commands) {
        const int kind = reader.integer();
        Detail::require(kind >= int(Kind::Begin) && kind <= int(Kind::Smoothing), "Invalid surface command kind");
        command.kind = static_cast<Kind>(kind);
        command.scale = reader.readBoolean();
        command.lineSmoothing = reader.readBoolean();
        command.width = reader.scalar();
        command.pointSize = reader.scalar();
        for (auto* colour : { &command.first, &command.last }) {
            for (auto& value : colour->v) {
                value = reader.scalar();
            }
        }
        command.positions.resize(static_cast<std::size_t>(reader.count(8, 36 + counterTail)));
        for (auto& position : command.positions) {
            position = reader.point();
        }
        command.textureRole = reader.integer();
        command.target = reader.rectangle();
        command.source = reader.rectangle();
    }
    for (auto& work : result.work) {
        work.updates = reader.wide();
        work.reductions = reader.wide();
        work.restores = reader.wide();
    }
    result.guidePreparations = reader.wide();
    result.guideWaveformPreparations = reader.wide();
    for (auto* value : { &result.copies.vertices, &result.copies.owners, &result.copies.deepMesh,
                         &result.copies.json, &result.copies.xml }) {
        *value = reader.wide();
    }
    reader.finish();
    return result;
}

inline Preview loadPreview(const juce::File& file) {
    const auto bytes = Detail::load(file);
    Detail::Reader reader(bytes);
    Detail::require(reader.integer() == 1, "Unsupported surface preview version");
    Preview result;
    result.event = reader.integer();
    result.group = reader.integer();
    result.tokenValid = reader.readBoolean();
    result.candidateFile = reader.string();
    result.durableVertices = reader.integer();
    result.durableCubes = reader.integer();
    result.effectiveRole = reader.integer();
    result.rawRole = reader.integer();
    result.candidate = Detail::mesh(reader, 32);
    result.sampleable = reader.readBoolean();
    result.zeroIndex = reader.integer();
    result.oneIndex = reader.integer();
    result.padding = reader.integer();
    result.wraps = reader.readBoolean();
    result.intercepts.resize(static_cast<std::size_t>(reader.count(16, 8)));
    for (auto& intercept : result.intercepts) {
        intercept.position = reader.point();
        intercept.sharpness = reader.scalar();
        intercept.cube = reader.integer();
    }
    result.x = reader.scalars(4);
    result.y = reader.scalars();
    reader.finish();
    return result;
}

inline std::optional<Trace> read(const juce::String& name) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_AUTHORING_ORIGINAL_DIR", {});
    return directory.isEmpty() ? std::nullopt : std::optional<Trace>(load(juce::File(directory).getChildFile(name + ".bin")));
}

inline std::optional<Preview> readPreview(const juce::String& name) {
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_AUTHORING_ORIGINAL_DIR", {});
    return directory.isEmpty() ? std::nullopt : std::optional<Preview>(
            loadPreview(juce::File(directory).getChildFile(name + ".preview.bin")));
}

}
