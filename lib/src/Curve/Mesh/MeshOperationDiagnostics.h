#pragma once

#include <cstddef>
#include <cstdint>

#ifndef AMARANTH_ENABLE_MESH_DIAGNOSTICS
    #define AMARANTH_ENABLE_MESH_DIAGNOSTICS 0
#endif

#if AMARANTH_ENABLE_MESH_DIAGNOSTICS
    #include <atomic>
#endif

// Aggregate native mesh operations, not synchronization or per-sample telemetry.
// Reset and compare at quiescent measurement boundaries. AmaranthLib exports the
// opt-in definition publicly so inline hooks use the same mode in every caller.
class MeshOperationDiagnostics {
public:
    struct Counts {
        std::uint64_t deepMeshCopies {};
        std::uint64_t vertexCopies {};
        std::uint64_t ownerEntriesCopied {};
        std::uint64_t jsonWrites {};
        std::uint64_t xmlWrites {};
    };

    static constexpr bool enabled() noexcept { return AMARANTH_ENABLE_MESH_DIAGNOSTICS != 0; }

  #if AMARANTH_ENABLE_MESH_DIAGNOSTICS
    static void reset() noexcept {
        deepMeshCopies.store(0, std::memory_order_relaxed);
        vertexCopies.store(0, std::memory_order_relaxed);
        ownerEntriesCopied.store(0, std::memory_order_relaxed);
        jsonWrites.store(0, std::memory_order_relaxed);
        xmlWrites.store(0, std::memory_order_relaxed);
    }

    static Counts counts() noexcept {
        return {
                deepMeshCopies.load(std::memory_order_relaxed),
                vertexCopies.load(std::memory_order_relaxed),
                ownerEntriesCopied.load(std::memory_order_relaxed),
                jsonWrites.load(std::memory_order_relaxed),
                xmlWrites.load(std::memory_order_relaxed) };
    }

    static void recordDeepMeshCopy() noexcept {
        deepMeshCopies.fetch_add(1, std::memory_order_relaxed);
    }

    // Includes assignment and ownerless interpolation scratch. Owner entries
    // distinguish copies carrying authored topology from scalar-only scratch.
    static void recordVertexCopy(std::size_t ownerCount) noexcept {
        vertexCopies.fetch_add(1, std::memory_order_relaxed);
        if (ownerCount != 0) {
            ownerEntriesCopied.fetch_add(ownerCount, std::memory_order_relaxed);
        }
    }

    static void recordJsonWrite() noexcept {
        jsonWrites.fetch_add(1, std::memory_order_relaxed);
    }

    static void recordXmlWrite() noexcept {
        xmlWrites.fetch_add(1, std::memory_order_relaxed);
    }

  #else
    static void reset() noexcept {}
    static Counts counts() noexcept { return {}; }
    static void recordDeepMeshCopy() noexcept {}
    static void recordVertexCopy(std::size_t) noexcept {}
    static void recordJsonWrite() noexcept {}
    static void recordXmlWrite() noexcept {}
  #endif

private:
  #if AMARANTH_ENABLE_MESH_DIAGNOSTICS
    static inline std::atomic<std::uint64_t> deepMeshCopies {};
    static inline std::atomic<std::uint64_t> vertexCopies {};
    static inline std::atomic<std::uint64_t> ownerEntriesCopied {};
    static inline std::atomic<std::uint64_t> jsonWrites {};
    static inline std::atomic<std::uint64_t> xmlWrites {};
  #endif
};
