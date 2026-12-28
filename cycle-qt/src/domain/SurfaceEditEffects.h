#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <UI/AsyncUIUpdateIntent.h>

#include "VertexCoordinateEdits.h"

class Settings;

namespace CycleQt {

// One surface's captured source effects for coordinate gestures. Numeric writes,
// frame ownership and selection algorithms remain with their existing owners.
class SurfaceEditEffects final {
    struct Lifetime;

public:
    struct Source {
        // Quiet facts; current admits the captured epoch through prepared gaps.
        std::function<bool()> current;
        std::function<bool()> active;
        std::function<bool()> raw;
        std::function<bool()> local;
        std::function<bool()> opposite;
        std::function<void(bool)> detail;
        std::function<void(bool, bool)> publish;
        std::optional<MeshLibrary::LayerTarget> target;
    };

    class Event final {
    public:
        Event(const Event&) = delete;
        Event& operator=(const Event&) = delete;
        // Owner/history/serial admission, independent of display-source eligibility.
        [[nodiscard]] bool alive() const;
        [[nodiscard]] bool valid() const;
        bool run(const std::function<bool()>& callback) const;

    private:
        friend class SurfaceEditEffects;
        explicit Event(SurfaceEditEffects& owner);
        [[nodiscard]] bool sameSource() const;

        std::shared_ptr<Lifetime> lifetime;
        std::uint64_t serial;
        Source source;
        SessionHistory::Operation operation;
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
        bool loweredDetail {};
    };

    struct ReleaseState {
        bool changed {};
        bool loweredDetail {};
    };

    struct Completion {
        bool accepted {};
        // Original release-phase eligibility, independent of inverse writes.
        bool refreshRequested {};
        bool recorded {};
        // A final numeric segment can replace the retained movement intent
        // without preparing before the physical release hook.
        std::optional<ReleaseState> releaseState;
    };

    SurfaceEditEffects(SessionHistory& history, Settings& settings);
    ~SurfaceEditEffects();
    SurfaceEditEffects(const SurfaceEditEffects&) = delete;
    SurfaceEditEffects& operator=(const SurfaceEditEffects&) = delete;

    bool capture(Source source);
    // Accepted membership remains a gesture change even before coordinates move.
    void retainChange();
    // Keep this scope across the numeric operation and its checked callbacks.
    Event beginEvent();
    bool prepareCaptured(const ReleaseState& state, const Event& event);
    bool refreshMovement(const Movement& movement, const Event& event);
    Completion captureCompletion(Completion completion) const;
    // Resume after quiet input retirement and storage changes with a fresh source.
    bool resumeRetiredCompletion(const Completion& completion, Source source);
    // The caller commits its numeric delta before invoking physical completion.
    bool finish(const Completion& completion, const Event& event,
                const std::function<bool()>& physicalUp = {});
    bool prepareReplay(std::optional<VertexCoordinateEdits::Target> replayed, Source source,
                       const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared);
    bool prepareTargetReplay(const MeshLibrary::LayerTarget& target, Source source,
                             const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared);
    // The real source preparation completed before this checked local adoption.
    bool adoptPreparedTarget(const MeshLibrary::LayerTarget& target, Source source,
                             const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared);
    void abandonQuiet();
    void flushPending();
    bool pending() const { return m_intent.pending() || bool(m_retiredDetail); }
    bool restorationPending() const { return m_intent.restorationPending(); }

private:
    bool finish(const Completion& completion, const Event& event,
                const std::function<bool()>& physicalUp, bool detailAlreadyRestored);
    bool completeTarget(const MeshLibrary::LayerTarget& target, Source source,
                        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared, bool prepareRaw);
    static bool prepareSource(const Event& event, bool prepareRaw);
    bool refresh(const Event& event);
    bool realtime() const;
    static bool publish(bool prepared, bool canonical, const Event& event);

    SessionHistory& m_history;
    Settings& m_settings;
    Source m_source;
    std::shared_ptr<Lifetime> m_lifetime;
    AsyncUIUpdateIntent m_intent;
    // Quiet retirement retains checked cleanup for a later normal flush only.
    std::function<void(bool)> m_retiredDetail;
    bool m_changed {};
    bool m_lowered {};
    bool m_reduced {};
};

}
