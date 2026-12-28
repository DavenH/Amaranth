#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace GraphicPreparationObservation {

using Clock = std::chrono::steady_clock;
using Anchor = Clock::time_point;

enum class Phase {
    Queue,
    Drain,
    Detail,
    Source,
    AudioAcquired,
    Canonical,
    CalculationAcquired,
    GuidesAcquired,
    RestoreInputs,
    EnvelopeInputs,
    Stage,
    CaptureTime,
    TimeColumnsAcquired,
    CaptureFrequency,
    FrequencyColumnsAcquired,
    Cohort,
    ScalarRecipe,
    Scalar,
    Publication,
    Projection,
    FrameReady,
    ItemSync,
    Material,
    PayloadCopy,
    UploadEnqueue,
    PaintedItemSync,
    ColumnItemSync,
    PayloadRetain
};

// Observation facts only. Generations retain their existing model meanings;
// timestamps and these facts do not certify completed C1 render content.
struct Facts {
    std::uint64_t inputOrdinal {};
    std::uint64_t morphGeneration {};
    std::uint64_t loadGeneration {};
    int width {};
    int viewStage {};
    int primaryAxis {};
    int numericStage { -1 };
    std::uint8_t detailMask {};
    // Copied render-packet facts only. Addresses are opaque diagnostic identity;
    // projectionOrdinal is the existing item's observed projection count.
    std::uintptr_t productIdentity {};
    std::uintptr_t frameIdentity {};
    std::uint64_t projectionOrdinal {};
    std::uint64_t payloadBytes {};
    int payloadWidth {};
    int payloadHeight {};
    // Opaque toolkit target identity only; no object or render product is retained.
    std::uintptr_t toolkitItemIdentity {};
};

struct Row {
    Phase phase {};
    Facts facts;
    std::int64_t beginNanoseconds {};
    std::int64_t endNanoseconds { -1 };
    bool complete {};
};

constexpr std::size_t capacity = 512;

struct Snapshot {
    std::array<Row, capacity> rows;
    std::size_t size {};
    std::size_t incomplete {};
    std::uint64_t dropped {};
};

struct Handle;

std::int64_t elapsed(Anchor anchor);

// Allocated at setup. Appending and completing reserve no storage, call no
// observer and acquire no engine lock. A scope retains this owner independently
// of the instrumented model's lifetime. Read snapshots outside measurement.
class Records final {
public:
    explicit Records(Anchor anchor);
    Snapshot snapshot() const;

private:
    friend class Span;
    friend void mark(const Handle& observation, Phase phase);

    std::size_t begin(Phase phase, const Facts& facts);
    void complete(std::size_t index);

    const Anchor m_anchor;
    mutable std::mutex m_mutex;
    Snapshot m_data;
};

struct Handle {
    std::shared_ptr<Records> records;
    Facts facts;

    explicit operator bool() const { return records != nullptr; }
};

class Span final {
public:
    Span(const Handle& observation, Phase phase);
    ~Span();
    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;

private:
    std::shared_ptr<Records> m_records;
    std::size_t m_index { capacity };
};

void mark(const Handle& observation, Phase phase);

}
